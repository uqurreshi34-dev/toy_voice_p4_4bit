// Float MatMul for FEMTO-ML's generated attention steps, arranged for speed (see fast_matmul.c).
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

// Y[bt][i][j] = sum over p = 0..k-1, in that order, of A[bt][i][p] * B[b][p][j], where b = bt when
// b_batched, else 0 (one B shared by every batch item). Same results as FEMTO's generated loop.
void matmul_f32(const float *a, const float *b, float *y, int batch, int m, int k, int n, int b_batched);

#ifdef __cplusplus
}
#endif
