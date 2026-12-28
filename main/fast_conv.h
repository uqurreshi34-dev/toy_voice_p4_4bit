// Float Conv1D for FEMTO-ML's NCL layout, arranged for speed (see fast_conv.c).
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

// y[n][k][lo] = bias[k] + sum over c, fw of x[n][c][lo*stride + fw*dil - pad] * w[k][c][fw],
// taps outside the input skipped; bias may be NULL. Same results as FEMTO's generated loop.
void conv1d_f32_ncl(const float *x, const float *w, const float *bias, float *y,
                    int n_batch, int cin, int l_in, int k_out, int kw, int lo_len,
                    int stride, int dil, int pad);

// y[n][co][lo] = sum over ci, li, fw with lo = li*stride + fw*dil - pad of x[n][ci][li] * w[ci][co][fw]
// (no bias): FEMTO's ConvTranspose1D, same order of additions, same results.
void conv_transpose1d_f32_ncl(const float *x, const float *w, float *y, int n_batch, int cin, int cout,
                              int l_in, int l_out, int kw, int stride, int dil, int pad);

#ifdef __cplusplus
}
#endif
