// Int8 Conv1D around the cousin's P4 vector maths, on both of the ESP32-P4's cores (see ear_int8.c).
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Same arguments and same output bytes as conv1d_ncl_s8_fscale_simd / conv1d_ncl_s8_flut_simd.
int ear_conv_s8_fscale(const int8_t *i, const int8_t *f, const int32_t *bi, int8_t *o, int B, int C, int L, int OC,
                       int K, int S, int pL, int pR, int D, bool oiw, int32_t iz, int32_t fz, const float *sc,
                       int32_t oz, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn,
                       int32_t mx);
int ear_conv_s8_flut(const int8_t *i, const int8_t *f, const int32_t *bi, int8_t *o, int B, int C, int L, int OC,
                     int K, int S, int pL, int pR, int D, bool oiw, int32_t iz, int32_t fz, const float *sc,
                     const int8_t *lut, int32_t oz, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb,
                     int32_t mn, int32_t mx);

// One int8 layer with kernel 1 whose filters are ready to use: rows row_bytes apart (a multiple of 16, 16-byte
// aligned, zeros at the end) and offset = bias - zero_in * (sum of the filter) worked out in advance.
// x: [inputs][length], y: [outputs][length]. The same output bytes as the kernels above.
void ear_dense_s8(const int8_t *x, int zero_in, const int8_t *rows, int row_bytes, const int32_t *offset, const float *scale,
                  const int8_t *lut, int8_t *y, int inputs, int outputs, int length, int zero_out);

// The fast memory these layers work in. Between two sentences others may use it (room.h).
uint8_t *ear_int8_pool(size_t *size);
