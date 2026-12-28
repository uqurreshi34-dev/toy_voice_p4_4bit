// Float Conv1D for FEMTO-ML's NCL layout, arranged for speed on the ESP32-P4.
//
// FEMTO's generated float Conv1D loops over every output, then every input channel and tap, with a
// bounds check on each multiply and one running sum at a time. The P4 core issues instructions in
// order, so each multiply-add waits for the one before it. Here:
//   - outputs whose taps all fall inside the input (nearly all of them) are worked 8 at a time in
//     registers, with up to 4 taps per pass: each loaded input value serves up to 4 multiply-adds
//     and each loaded weight 8, with no bounds check and no store until the end;
//   - the few outputs at the edges, and any stride other than 1, use the original loop;
//   - each output channel's weights are copied once into internal RAM;
//   - large layers are shared between the two cores: half the output channels each, or, for a
//     layer with one output channel, half the outputs each.
//
// Each output still adds bias, then input channels in order, then taps in order, skipping taps
// outside the input, exactly as FEMTO's loop does: the results are bit-identical to it.
//
// ConvTranspose1D (conv_transpose1d_f32_ncl) keeps FEMTO's order too: for each output, input
// channels in order, then input positions in order. FEMTO adds each product into the output in
// memory; here each output gathers its own products in a register, in that same order, and is
// stored once. Batch items, or output channels, are shared between the cores.
#include <stddef.h>
#include <string.h>
#include "fast_conv.h"
#include "two_cores.h"

// Largest Cin x Kw whose weights are copied to the stack (Jenny's largest is 48 x 4 = 192).
#define MAX_TAPS 1024

// Below this many multiply-adds, handing half to core 1 costs more than it saves.
#define TWO_CORE_MIN_MACS 200000

typedef struct {
    const float *x, *w, *bias;
    float *y;
    int n_batch, cin, l_in, k_out, kw, lo_len, stride, dil, pad;
} Conv;

static inline float one_output(const float *xn, const float *wk, float b, int cin, int l_in, int kw,
                               int lo, int stride, int dil, int pad)
{
    float acc = b;
    for (int c = 0; c < cin; c++)
        for (int fw = 0; fw < kw; fw++) {
            int il = lo * stride + fw * dil - pad;
            if (il >= 0 && il < l_in) acc += xn[(size_t)c * l_in + il] * wk[c * kw + fw];
        }
    return acc;
}

// Output channels [k0, k1) and outputs [lo0, lo1) of every batch item.
static void conv_part(const Conv *p, int k0, int k1, int lo0, int lo1)
{
    float wbuf[MAX_TAPS];
    const int cin = p->cin, l_in = p->l_in, kw = p->kw, lo_len = p->lo_len;
    const int stride = p->stride, dil = p->dil, pad = p->pad, taps = cin * kw;

    // Outputs [inner_lo, inner_hi) read only inside the input for every tap (stride 1).
    int inner_lo = pad;
    int inner_hi = l_in - (kw - 1) * dil + pad;
    if (stride != 1 || inner_lo < 0) inner_lo = inner_hi = 0;
    if (inner_lo < lo0) inner_lo = lo0;
    if (inner_hi > lo1) inner_hi = lo1;
    if (inner_lo > inner_hi) inner_lo = inner_hi;

    for (int n = 0; n < p->n_batch; n++) {
        const float *xn = p->x + (size_t)n * cin * l_in;
        float *yn = p->y + (size_t)n * p->k_out * lo_len;

        for (int k = k0; k < k1; k++) {
            const float *wk = p->w + (size_t)k * taps;
            if (taps <= MAX_TAPS) {
                memcpy(wbuf, wk, sizeof(float) * taps);
                wk = wbuf;
            }
            const float b = p->bias ? p->bias[k] : 0.0f;
            float *yk = yn + (size_t)k * lo_len;

            int lo = lo0;
            for (; lo < inner_lo; lo++)
                yk[lo] = one_output(xn, wk, b, cin, l_in, kw, lo, stride, dil, pad);

            for (; lo + 8 <= inner_hi; lo += 8) {
                float a0 = b, a1 = b, a2 = b, a3 = b, a4 = b, a5 = b, a6 = b, a7 = b;
                for (int c = 0; c < cin; c++) {
                    const float *xc = xn + (size_t)c * l_in + lo - pad;
                    const float *wc = wk + c * kw;
                    int fw = 0;
                    if (dil == 1) {
                        // 4 taps at a time: inputs xc[fw .. fw + 10] serve outputs lo .. lo + 7.
                        // Each output still adds tap fw, then fw + 1, fw + 2, fw + 3.
                        for (; fw + 4 <= kw; fw += 4) {
                            const float *s = xc + fw;
                            const float w0 = wc[fw], w1 = wc[fw + 1], w2 = wc[fw + 2], w3 = wc[fw + 3];
                            const float x0 = s[0], x1 = s[1], x2 = s[2], x3 = s[3], x4 = s[4], x5 = s[5];
                            const float x6 = s[6], x7 = s[7], x8 = s[8], x9 = s[9], x10 = s[10];
                            a0 += x0 * w0; a1 += x1 * w0; a2 += x2 * w0; a3 += x3 * w0;
                            a4 += x4 * w0; a5 += x5 * w0; a6 += x6 * w0; a7 += x7 * w0;
                            a0 += x1 * w1; a1 += x2 * w1; a2 += x3 * w1; a3 += x4 * w1;
                            a4 += x5 * w1; a5 += x6 * w1; a6 += x7 * w1; a7 += x8 * w1;
                            a0 += x2 * w2; a1 += x3 * w2; a2 += x4 * w2; a3 += x5 * w2;
                            a4 += x6 * w2; a5 += x7 * w2; a6 += x8 * w2; a7 += x9 * w2;
                            a0 += x3 * w3; a1 += x4 * w3; a2 += x5 * w3; a3 += x6 * w3;
                            a4 += x7 * w3; a5 += x8 * w3; a6 += x9 * w3; a7 += x10 * w3;
                        }
                        if (fw + 3 == kw) {  // 3 taps left (kernel 3, 7, 11 ...)
                            const float *s = xc + fw;
                            const float w0 = wc[fw], w1 = wc[fw + 1], w2 = wc[fw + 2];
                            const float x0 = s[0], x1 = s[1], x2 = s[2], x3 = s[3], x4 = s[4], x5 = s[5];
                            const float x6 = s[6], x7 = s[7], x8 = s[8], x9 = s[9];
                            a0 += x0 * w0; a1 += x1 * w0; a2 += x2 * w0; a3 += x3 * w0;
                            a4 += x4 * w0; a5 += x5 * w0; a6 += x6 * w0; a7 += x7 * w0;
                            a0 += x1 * w1; a1 += x2 * w1; a2 += x3 * w1; a3 += x4 * w1;
                            a4 += x5 * w1; a5 += x6 * w1; a6 += x7 * w1; a7 += x8 * w1;
                            a0 += x2 * w2; a1 += x3 * w2; a2 += x4 * w2; a3 += x5 * w2;
                            a4 += x6 * w2; a5 += x7 * w2; a6 += x8 * w2; a7 += x9 * w2;
                            fw += 3;
                        }
                    }
                    for (; fw < kw; fw++) {
                        const float wv = wc[fw];
                        const float *s = xc + fw * dil;
                        a0 += s[0] * wv;
                        a1 += s[1] * wv;
                        a2 += s[2] * wv;
                        a3 += s[3] * wv;
                        a4 += s[4] * wv;
                        a5 += s[5] * wv;
                        a6 += s[6] * wv;
                        a7 += s[7] * wv;
                    }
                }
                yk[lo] = a0;
                yk[lo + 1] = a1;
                yk[lo + 2] = a2;
                yk[lo + 3] = a3;
                yk[lo + 4] = a4;
                yk[lo + 5] = a5;
                yk[lo + 6] = a6;
                yk[lo + 7] = a7;
            }

            for (; lo < lo1; lo++)
                yk[lo] = one_output(xn, wk, b, cin, l_in, kw, lo, stride, dil, pad);
        }
    }
}

// Half the layer: by output channels when there are several, else by outputs.
static void conv_half(void *arg, int part)
{
    const Conv *p = (const Conv *)arg;

    if (p->k_out >= 2) {
        int mid = p->k_out / 2;
        conv_part(p, part ? mid : 0, part ? p->k_out : mid, 0, p->lo_len);
    } else {
        int mid = p->lo_len / 2;
        conv_part(p, 0, p->k_out, part ? mid : 0, part ? p->lo_len : mid);
    }
}

void conv1d_f32_ncl(const float *x, const float *w, const float *bias, float *y,
                    int n_batch, int cin, int l_in, int k_out, int kw, int lo_len,
                    int stride, int dil, int pad)
{
    Conv p = {x, w, bias, y, n_batch, cin, l_in, k_out, kw, lo_len, stride, dil, pad};
    long macs = (long)n_batch * k_out * lo_len * cin * kw;

    if (macs >= TWO_CORE_MIN_MACS)
        two_cores_run(conv_half, &p);
    else
        conv_part(&p, 0, k_out, 0, lo_len);
}

typedef struct {
    const float *x, *w;
    float *y;
    int n_batch, cin, cout, l_in, l_out, kw, stride, dil, pad;
} ConvT;

// FEMTO's order for one output: input channels in order, then input positions in order.
static void convt_scatter(const ConvT *p, int n, int co)
{
    const int cin = p->cin, cout = p->cout, l_in = p->l_in, l_out = p->l_out, kw = p->kw;
    const int stride = p->stride, dil = p->dil, pad = p->pad;
    float *yc = p->y + ((size_t)n * cout + co) * l_out;
    for (int lo = 0; lo < l_out; lo++) yc[lo] = 0.0f;

    for (int ci = 0; ci < cin; ci++) {
        const float *xc = p->x + ((size_t)n * cin + ci) * l_in;
        const float *wc = p->w + ((size_t)ci * cout + co) * kw;

        for (int li = 0; li < l_in; li++) {
            const float xv = xc[li];
            const int base = li * stride - pad;
            for (int fw = 0; fw < kw; fw++) {
                int lo = base + fw * dil;
                if (lo >= 0 && lo < l_out) yc[lo] += xv * wc[fw];
            }
        }
    }
}

// The same sums gathered per output (dilation 1): output lo takes input li through tap
// fw = lo + pad - li * stride, for every li that gives 0 <= fw < kw, in rising li.
static void convt_gather(const ConvT *p, int n, int co)
{
    const int cin = p->cin, cout = p->cout, l_in = p->l_in, l_out = p->l_out, kw = p->kw;
    const int stride = p->stride, pad = p->pad;
    float *yc = p->y + ((size_t)n * cout + co) * l_out;
    const float *xn = p->x + (size_t)n * cin * l_in;

    for (int lo = 0; lo < l_out; lo++) {
        const int base = lo + pad;
        int li_max = base / stride;
        if (li_max > l_in - 1) li_max = l_in - 1;
        const int first = base - (kw - 1);
        const int li_min = first <= 0 ? 0 : (first + stride - 1) / stride;
        float acc = 0.0f;
        for (int ci = 0; ci < cin; ci++) {
            const float *xc = xn + (size_t)ci * l_in;
            const float *wc = p->w + ((size_t)ci * cout + co) * kw + base;
            for (int li = li_min; li <= li_max; li++) acc += xc[li] * wc[-li * stride];
        }
        yc[lo] = acc;
    }
}

// Kernel width == stride, no padding (the 4x upsampler): output li * stride + r takes only input li,
// through tap r. Each output still adds its input channels in order.
#define CONVT_MAX_CIN 32
static void convt_phase(const ConvT *p, int n, int co)
{
    const int cin = p->cin, cout = p->cout, l_in = p->l_in, l_out = p->l_out, kw = p->kw;
    float *yc = p->y + ((size_t)n * cout + co) * l_out;
    const float *xn = p->x + (size_t)n * cin * l_in;
    float wt[CONVT_MAX_CIN * 16];          // [r][ci]
    for (int ci = 0; ci < cin; ci++)
        for (int r = 0; r < kw; r++) wt[r * cin + ci] = p->w[((size_t)ci * cout + co) * kw + r];

    int lo = 0;
    for (int li = 0; li < l_in && lo < l_out; li++) {
        float xv[CONVT_MAX_CIN];
        for (int ci = 0; ci < cin; ci++) xv[ci] = xn[(size_t)ci * l_in + li];
        for (int r = 0; r < kw && lo < l_out; r++, lo++) {
            const float *wr = wt + r * cin;
            float acc = 0.0f;
            for (int ci = 0; ci < cin; ci++) acc += xv[ci] * wr[ci];
            yc[lo] = acc;
        }
    }
    for (; lo < l_out; lo++) yc[lo] = 0.0f;  // outputs past the last input get nothing
}

// Batch items [n0, n1), output channels [c0, c1).
static void convt_part(const ConvT *p, int n0, int n1, int c0, int c1)
{
    const int gather = p->dil == 1 && p->pad >= 0 && p->stride >= 1;
    const int phase = p->dil == 1 && p->pad == 0 && p->kw == p->stride && p->kw <= 16 && p->cin <= CONVT_MAX_CIN;
    for (int n = n0; n < n1; n++)
        for (int co = c0; co < c1; co++) {
            if (phase)
                convt_phase(p, n, co);
            else if (gather)
                convt_gather(p, n, co);
            else
                convt_scatter(p, n, co);
        }
}

static void convt_half(void *arg, int part)
{
    const ConvT *p = (const ConvT *)arg;

    if (p->n_batch >= 2) {
        int mid = p->n_batch / 2;
        convt_part(p, part ? mid : 0, part ? p->n_batch : mid, 0, p->cout);
    } else {
        int mid = p->cout / 2;
        convt_part(p, 0, p->n_batch, part ? mid : 0, part ? p->cout : mid);
    }
}

void conv_transpose1d_f32_ncl(const float *x, const float *w, float *y, int n_batch, int cin, int cout,
                              int l_in, int l_out, int kw, int stride, int dil, int pad)
{
    ConvT p = {x, w, y, n_batch, cin, cout, l_in, l_out, kw, stride, dil, pad};
    long macs = (long)n_batch * cin * cout * l_in * kw;

    if (macs >= TWO_CORE_MIN_MACS && (n_batch >= 2 || cout >= 2))
        two_cores_run(convt_half, &p);
    else
        convt_part(&p, 0, n_batch, 0, cout);
}
