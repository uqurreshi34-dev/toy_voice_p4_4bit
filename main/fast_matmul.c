// FEMTO-ML writes MatMul as one running sum per output: for each (i, j), acc += A[i][p] * B[p][j]
// for p = 0..K-1. That reads B down a column (a new cache line per multiply) and keeps one sum in
// flight, so the in-order cores mostly wait.
//
// Here a block of 4 rows x 4 columns (16 outputs) is summed side by side: each A[i][p] loaded is
// used 4 times and each B[p][j] 4 times, and B is read along its rows. Rows left over use 8 outputs
// of one row at a time. Every output still starts at 0 and adds its products for
// p = 0, 1, 2, ... in the same order, so each result is the same as the generated loop's. Rows are
// split between the two cores when the step is big enough.
#include "fast_matmul.h"

#include "two_cores.h"

// Below this many multiply-adds, handing half to core 1 costs more than it saves.
#define TWO_CORE_MIN_MACS 200000L

typedef struct {
    const float *a, *b;
    float *y;
    int batch, m, k, n, b_batched;
} MatMul;

// One row: 8 outputs at a time, then one at a time.
static void matmul_row(const float *ai, const float *bb, float *yi, int k, int n)
{
    int j = 0;
    for (; j + 8 <= n; j += 8) {
        float s0 = 0.f, s1 = 0.f, s2 = 0.f, s3 = 0.f, s4 = 0.f, s5 = 0.f, s6 = 0.f, s7 = 0.f;
        const float *bp = bb + j;

        for (int q = 0; q < k; q++, bp += n) {
            const float av = ai[q];
            s0 += av * bp[0];
            s1 += av * bp[1];
            s2 += av * bp[2];
            s3 += av * bp[3];
            s4 += av * bp[4];
            s5 += av * bp[5];
            s6 += av * bp[6];
            s7 += av * bp[7];
        }
        yi[j] = s0;
        yi[j + 1] = s1;
        yi[j + 2] = s2;
        yi[j + 3] = s3;
        yi[j + 4] = s4;
        yi[j + 5] = s5;
        yi[j + 6] = s6;
        yi[j + 7] = s7;
    }

    for (; j < n; j++) {
        float s = 0.f;
        for (int q = 0; q < k; q++)
            s += ai[q] * bb[(long)q * n + j];
        yi[j] = s;
    }
}

// Rows ai .. ai + 3 (same batch item): 4 x 4 outputs at a time, leftover columns one by one.
static void matmul_4rows(const float *ai, const float *bb, float *yi, int k, int n)
{
    const float *a0 = ai, *a1 = ai + k, *a2 = ai + 2 * k, *a3 = ai + 3 * k;
    float *y0 = yi, *y1 = yi + n, *y2 = yi + 2 * n, *y3 = yi + 3 * n;
    int j = 0;
    for (; j + 4 <= n; j += 4) {
        float s00 = 0.f, s01 = 0.f, s02 = 0.f, s03 = 0.f, s10 = 0.f, s11 = 0.f, s12 = 0.f, s13 = 0.f;
        float s20 = 0.f, s21 = 0.f, s22 = 0.f, s23 = 0.f, s30 = 0.f, s31 = 0.f, s32 = 0.f, s33 = 0.f;
        const float *bp = bb + j;

        for (int q = 0; q < k; q++, bp += n) {
            const float b0 = bp[0], b1 = bp[1], b2 = bp[2], b3 = bp[3];
            const float v0 = a0[q], v1 = a1[q], v2 = a2[q], v3 = a3[q];
            s00 += v0 * b0; s01 += v0 * b1; s02 += v0 * b2; s03 += v0 * b3;
            s10 += v1 * b0; s11 += v1 * b1; s12 += v1 * b2; s13 += v1 * b3;
            s20 += v2 * b0; s21 += v2 * b1; s22 += v2 * b2; s23 += v2 * b3;
            s30 += v3 * b0; s31 += v3 * b1; s32 += v3 * b2; s33 += v3 * b3;
        }
        y0[j] = s00; y0[j + 1] = s01; y0[j + 2] = s02; y0[j + 3] = s03;
        y1[j] = s10; y1[j + 1] = s11; y1[j + 2] = s12; y1[j + 3] = s13;
        y2[j] = s20; y2[j + 1] = s21; y2[j + 2] = s22; y2[j + 3] = s23;
        y3[j] = s30; y3[j + 1] = s31; y3[j + 2] = s32; y3[j + 3] = s33;
    }

    for (; j < n; j++) {
        float t0 = 0.f, t1 = 0.f, t2 = 0.f, t3 = 0.f;
        for (int q = 0; q < k; q++) {
            const float bv = bb[(long)q * n + j];
            t0 += a0[q] * bv;
            t1 += a1[q] * bv;
            t2 += a2[q] * bv;
            t3 += a3[q] * bv;
        }
        y0[j] = t0;
        y1[j] = t1;
        y2[j] = t2;
        y3[j] = t3;
    }
}

static void matmul_rows(const MatMul *p, int row0, int row1)
{
    const int m = p->m, k = p->k, n = p->n;

    for (int row = row0; row < row1;) {
        const int bt = row / m;
        const float *ai = p->a + (long)row * k;
        const float *bb = p->b + (p->b_batched ? (long)bt * k * n : 0);
        float *yi = p->y + (long)row * n;

        if (row + 4 <= row1 && (row + 3) / m == bt) {
            matmul_4rows(ai, bb, yi, k, n);
            row += 4;
        } else {
            matmul_row(ai, bb, yi, k, n);
            row += 1;
        }
    }
}

static void matmul_half(void *arg, int part)
{
    const MatMul *p = (const MatMul *)arg;
    const int rows = p->batch * p->m;
    const int mid = rows / 2;
    matmul_rows(p, part ? mid : 0, part ? rows : mid);
}

void matmul_f32(const float *a, const float *b, float *y, int batch, int m, int k, int n, int b_batched)
{
    MatMul p = {a, b, y, batch, m, k, n, b_batched};
    const long macs = (long)batch * m * k * n;

    if (macs >= TWO_CORE_MIN_MACS && batch * m >= 2)
        two_cores_run(matmul_half, &p);
    else
        matmul_rows(&p, 0, batch * m);
}
