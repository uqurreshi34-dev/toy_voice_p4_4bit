// Float depthwise Conv1D (one filter per channel) for FEMTO-ML's NCL layout, on both cores.
#pragma once

// y[c][t] = bias[c] + sum over k of x[c][t + k - pad] * w[c][k], taps outside the input skipped.
// The same order of additions as FEMTO's generated loop. Stride 1, no dilation.
void depthwise1d_f32_ncl(const float *x, const float *w, const float *bias, float *y, int channels, int l_in,
                         int kernel, int l_out, int pad);
