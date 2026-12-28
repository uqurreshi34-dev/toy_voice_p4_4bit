// FEMTO-ML writes each step of the model as its own pass over memory. Some runs of steps only move
// numbers about, or work each int8 value on its own; with 256 possible values, that is one table.
#include "ear_folds.h"
#include <math.h>
#include <string.h>
#include "two_cores.h"

static void look_up(const int8_t *x, int8_t *y, const int8_t *table, int n)
{
    const int8_t *t = table + 128;
    for (int i = 0; i < n; ++i) y[i] = t[x[i]];
}

typedef struct {
    const int8_t *x, *table;
    int8_t *y;
    int8_t pad_value;
    int freqs, out_freqs, kernel, block, channels, frames;
} Fold;

static void freq_windows_half(void *arg, int part)
{
    const Fold *p = (const Fold *)arg;
    const int mid = p->out_freqs / 2;
    for (int f = part ? mid : 0; f < (part ? p->out_freqs : mid); ++f) {
        for (int k = 0; k < p->kernel; ++k) {
            const int from = 2 * f + k - 1;
            int8_t *to = p->y + ((long)f * p->kernel + k) * p->block;
            if (from < 0 || from >= p->freqs)
                memset(to, p->pad_value, p->block);
            else
                look_up(p->x + (long)from * p->block, to, p->table, p->block);
        }
    }
}

void fold_freq_windows(const int8_t *x, int8_t *y, const int8_t table[256], int8_t pad_value, int freqs,
                       int out_freqs, int kernel, int block)
{
    Fold p = {.x = x, .table = table, .y = y, .pad_value = pad_value, .freqs = freqs, .out_freqs = out_freqs,
              .kernel = kernel, .block = block};
    two_cores_run(freq_windows_half, &p);
}

static void flatten_half(void *arg, int part)
{
    const Fold *p = (const Fold *)arg;
    const int mid = p->channels / 2;
    for (int c = part ? mid : 0; c < (part ? p->channels : mid); ++c) {
        for (int f = 0; f < p->freqs; ++f)
            look_up(p->x + ((long)f * p->channels + c) * p->frames, p->y + ((long)c * p->freqs + f) * p->frames,
                    p->table, p->frames);
    }
}

void fold_flatten(const int8_t *x, int8_t *y, const int8_t table[256], int freqs, int channels, int frames)
{
    Fold p = {.x = x, .table = table, .y = y, .freqs = freqs, .channels = channels, .frames = frames};
    two_cores_run(flatten_half, &p);
}

typedef struct {
    const int8_t *x;
    float *y;
    int count;
    float value[256], sigmoid[256];
} Gate;

static void gate_half(void *arg, int part)
{
    const Gate *p = (const Gate *)arg;
    const int8_t *a = p->x, *b = p->x + p->count;
    const float *value = p->value + 128, *sigmoid = p->sigmoid + 128;
    const int mid = p->count / 2;
    for (int i = part ? mid : 0; i < (part ? p->count : mid); ++i) p->y[i] = value[a[i]] * sigmoid[b[i]];
}

void fold_gate(const int8_t *x, float *y, int count, float scale, int zero)
{
    Gate p = {.x = x, .y = y, .count = count};
    for (int q = -128; q < 128; ++q) {
        const float v = scale * (float)(q - zero);
        p.value[q + 128] = v;
        p.sigmoid[q + 128] = 1.0f / (1.0f + expf(-v));
    }
    two_cores_run(gate_half, &p);
}

typedef struct {
    const float *a, *b;
    float *y;
    int heads, m, k;
} Relative;

static void relative_half(void *arg, int part)
{
    const Relative *p = (const Relative *)arg;
    const int m = p->m, k = p->k, columns = 2 * m - 1, rows = p->heads * m, mid = rows / 2;

    for (int row = part ? mid : 0; row < (part ? rows : mid); ++row) {
        const int i = row % m;
        const float *a = p->a + (long)row * k;
        const float *b = p->b + (long)(row / m) * k * columns + (m - 1 - i);
        float *y = p->y + (long)row * m;
        int j = 0;
        // Eight outputs side by side, each adding its products in FEMTO's order.
        for (; j + 8 <= m; j += 8) {
            float s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0;
            const float *bp = b + j;
            for (int q = 0; q < k; ++q, bp += columns) {
                const float v = a[q];
                s0 += v * bp[0];
                s1 += v * bp[1];
                s2 += v * bp[2];
                s3 += v * bp[3];
                s4 += v * bp[4];
                s5 += v * bp[5];
                s6 += v * bp[6];
                s7 += v * bp[7];
            }
            y[j] = s0;
            y[j + 1] = s1;
            y[j + 2] = s2;
            y[j + 3] = s3;
            y[j + 4] = s4;
            y[j + 5] = s5;
            y[j + 6] = s6;
            y[j + 7] = s7;
        }
        for (; j < m; ++j) {
            float s = 0;
            for (int q = 0; q < k; ++q) s += a[q] * b[(long)q * columns + j];
            y[j] = s;
        }
    }
}

void fold_relative_matmul(const float *a, const float *b, float *y, int heads, int m, int k)
{
    Relative p = {a, b, y, heads, m, k};
    two_cores_run(relative_half, &p);
}

typedef struct {
    const int8_t *const *x;
    float *y;
    const float *scale;
    const int *zero;
    int heads, m;
} Scores;

static void scores_half(void *arg, int part)
{
    const Scores *p = (const Scores *)arg;
    const int m = p->m, mid = m / 2;
    for (int h = 0; h < p->heads; ++h) {
        const float scale = p->scale[h];
        const int zero = p->zero[h];
        for (int i = part ? mid : 0; i < (part ? m : mid); ++i) {
            const int8_t *x = p->x[h] + (long)(m - 1 - i) * m + i;
            float *y = p->y + ((long)h * m + i) * m;
            for (int j = 0; j < m; ++j, x += m) y[j] = scale * (float)((int)*x - zero);
        }
    }
}

void fold_table_scores(const int8_t *const *x, float *y, const float *scale, const int *zero, int heads, int m)
{
    Scores p = {x, y, scale, zero, heads, m};
    two_cores_run(scores_half, &p);
}

typedef struct {
    const float *x, *scale;
    int8_t *const *y;
    const int *zero;
    int heads, k, m;
} Heads;

static void heads_half(void *arg, int part)
{
    const Heads *p = (const Heads *)arg;
    const int m = p->m, k = p->k, columns = p->heads * k, mid = columns / 2;
    // A few columns at a time, so each row read from memory is used for all of them.
    for (int first = part ? mid : 0, end = part ? columns : mid, next; first < end; first = next) {
        const int h = first / k;
        const float scale = p->scale[h];
        const int zero = p->zero[h];
        next = first + 16 < end ? first + 16 : end;
        if (next > (h + 1) * k) next = (h + 1) * k;
        int8_t *y = p->y[h] + (long)(first - h * k) * m;
        for (int t = 0; t < m; ++t) {
            const float *x = p->x + (long)t * columns;
            for (int c = first; c < next; ++c) {
                int q = (int)lroundf(x[c] / scale) + zero;
                q = q < -128 ? -128 : q > 127 ? 127 : q;
                y[(c - first) * m + t] = (int8_t)q;
            }
        }
    }
}

void fold_heads_to_int8(const float *x, int8_t *const *y, const float *scale, const int *zero, int heads, int k, int m)
{
    Heads p = {x, scale, y, zero, heads, k, m};
    two_cores_run(heads_half, &p);
}
