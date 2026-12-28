// The cousin's P4 int8 Conv1D kernel, shared between the ESP32-P4's two cores (see fast_int8.c).
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Same arguments and same output bytes as conv1d_ncl_s8_fscale_simd; large layers run half their
// output channels on each core.
int conv1d_ncl_s8_fscale_simd_2core(const int8_t *i, const int8_t *f, const int32_t *bi, int8_t *o, int B, int C,
                                    int L, int OC, int K, int S, int pL, int pR, int D, bool oiw, int32_t iz,
                                    int32_t fz, const float *sc, int32_t oz, void *as, size_t ab, void *bs,
                                    size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx);

// The same for the kernel that puts each output through a 256-entry table.
int conv1d_ncl_s8_flut_simd_2core(const int8_t *i, const int8_t *f, const int32_t *bi, int8_t *o, int B, int C,
                                    int L, int OC, int K, int S, int pL, int pR, int D, bool oiw, int32_t iz,
                                    int32_t fz, const float *sc, const int8_t *lut, int32_t oz, void *as, size_t ab, void *bs,
                                    size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx);

#ifdef __cplusplus
}
#endif
