// Several of FEMTO-ML's generated steps done as one, with the same results (see ear_folds.c).
#pragma once
#include <stdint.h>

// Pad, slice every 2nd frequency at 3 offsets, stack and re-order, through a 256-entry table:
// y[f][k][block] = table[x[2 * f + k - 1][block]], pad_value outside 0..freqs-1.
void fold_freq_windows(const int8_t *x, int8_t *y, const int8_t table[256], int8_t pad_value, int freqs,
                       int out_freqs, int kernel, int block);

// y[(c * freqs + f)][t] = table[x[f][c][t]]
void fold_flatten(const int8_t *x, int8_t *y, const int8_t table[256], int freqs, int channels, int frames);

// Gated unit: x holds a then b (count int8 values each); y = value(a) * sigmoid(value(b)).
void fold_gate(const int8_t *x, float *y, int count, float scale, int zero);

// Attention's relative-position scores, only the ones that are kept:
// y[h][i][j] = sum over p of a[h][i][p] * b[h][p][m - 1 - i + j], b having 2 * m - 1 columns.
void fold_relative_matmul(const float *a, const float *b, float *y, int heads, int m, int k);

// The same scores when b is a fixed table and x[h] already holds head h's int8 products, one row per table column:
// y[h][i][j] = scale[h] * (x[h][m - 1 - i + j][i] - zero[h]).
void fold_table_scores(const int8_t *const *x, float *y, const float *scale, const int *zero, int heads, int m);

// Heads side by side in float -> one int8 block per head, time last:
// y[h][c][t] = round(x[t][h * k + c] / scale[h]) + zero[h], limited to int8.
void fold_heads_to_int8(const float *x, int8_t *const *y, const float *scale, const int *zero, int heads, int k, int m);
