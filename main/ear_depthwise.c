// Float depthwise Conv1D, four outputs at a time in registers, half the channels on each core.
#include "ear_depthwise.h"
#include "two_cores.h"

typedef struct {
    const float *x, *w, *bias;
    float *y;
    int channels, l_in, kernel, l_out, pad;
} Job;

static float one_output(const Job *j, const float *x, const float *w, float acc, int t)
{
    const int first = j->pad > t ? j->pad - t : 0;
    const int room = j->l_in + j->pad - t;
    const int last = room < j->kernel ? room : j->kernel;
    for (int k = first; k < last; ++k) acc += x[t + k - j->pad] * w[k];
    return acc;
}

static void half(void *arg, int part)
{
    const Job *j = (const Job *)arg;
    const int c0 = part ? j->channels / 2 : 0, c1 = part ? j->channels : j->channels / 2;
    // Outputs whose filter lies wholly inside the input need no edge checks.
    const int inner_start = j->pad < j->l_out ? j->pad : j->l_out;
    int inner_end = j->l_in + j->pad - j->kernel + 1;
    if (inner_end > j->l_out) inner_end = j->l_out;

    for (int c = c0; c < c1; ++c) {
        const float *x = j->x + (long)c * j->l_in, *w = j->w + (long)c * j->kernel;
        float *y = j->y + (long)c * j->l_out;
        const float bias = j->bias[c];
        int t = 0;
        for (; t < inner_start; ++t) y[t] = one_output(j, x, w, bias, t);
        for (; t + 4 <= inner_end; t += 4) {
            const float *in = x + t - j->pad;
            float a0 = bias, a1 = bias, a2 = bias, a3 = bias;
            for (int k = 0; k < j->kernel; ++k) {
                const float v = w[k];
                a0 += in[k] * v;
                a1 += in[k + 1] * v;
                a2 += in[k + 2] * v;
                a3 += in[k + 3] * v;
            }
            y[t] = a0;
            y[t + 1] = a1;
            y[t + 2] = a2;
            y[t + 3] = a3;
        }
        for (; t < j->l_out; ++t) y[t] = one_output(j, x, w, bias, t);
    }
}

void depthwise1d_f32_ncl(const float *x, const float *w, const float *bias, float *y, int channels, int l_in,
                         int kernel, int l_out, int pad)
{
    Job j = {x, w, bias, y, channels, l_in, kernel, l_out, pad};
    two_cores_run(half, &j);
}
