#ifndef ESP32_P4_PIE_COMMON_H
#define ESP32_P4_PIE_COMMON_H

#include <limits.h>
#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Uncomment if your integer mult/shift model uses simple (prod + half) >> rshift: */
/* #define REQUANT_SIMPLE_MUL_SHIFT */

/* Hardware FPU rounding mode for _lut, _flut, _fscale, _fscale_dq:
 *   "rne" = Round to Nearest, ties to Even (IEEE-754 / ONNX / TFLite default)
 *   "rmm" = Round to Nearest, ties to Max Magnitude (C roundf() semantics)
 */
#ifndef PIE_FPU_RND_MODE
#define PIE_FPU_RND_MODE "rne"
#endif

typedef struct {
  int32_t mult;
  int8_t  left_shift;
  int8_t  r_hi_shift;
  uint8_t right_ge_1;
  uint8_t pad;
  int64_t half;
} PieRequantParams;

typedef enum {
  PIE_EPILOGUE_INT       = 0, /* int8/uint8/int16 out via int32 mult[k], shift[k] */
  PIE_EPILOGUE_LUT       = 1, /* out via int32 mult[k], shift[k] -> lut (256 for s8/u8, 513 interp for s16) */
  PIE_EPILOGUE_FLUT      = 2, /* out via float scale[k] -> lut (256 for s8/u8, 513 interp for s16) */
  PIE_EPILOGUE_FSCALE    = 3, /* int8/uint8/int16 out via float scale[k] */
  PIE_EPILOGUE_F32       = 4, /* float out = (float)acc * scale[k] */
  PIE_EPILOGUE_DQ        = 5, /* float out = y_scale * (q_int_mult_shift - y_zp) */
  PIE_EPILOGUE_FSCALE_DQ = 6  /* float out = y_scale * (q_fscale - y_zp) */
} PieEpilogueMode;

typedef struct {
  PieEpilogueMode mode;
  const int32_t  *out_mult;
  const int32_t  *out_shift;
  const float    *fscale;
  const void     *lut;
  float           y_scale;
  int32_t         out_zp;
  int32_t         out_min;
  int32_t         out_max;
  const float    *fbias;      /* [out_ch] float bias for _f32_fbias (NULL = none) */
} PieEpilogue;

static inline void pie_ensure_enabled(void) {
  register uint32_t r_cfg asm("a0");
  asm volatile("esp.movx.r.cfg %0" : "=r"(r_cfg));
  (void)r_cfg;
}

static inline int32_t pie_fpu_round_i32(float x) {
  int32_t r;
  asm volatile("fcvt.w.s %0, %1, " PIE_FPU_RND_MODE : "=r"(r) : "f"(x));
  return r;
}

float pie_i64_to_f32_cold(int64_t x);

static inline float pie_i64_to_f32(int64_t x) {
  if (__builtin_expect((int64_t)(int32_t)x == x, 1)) {
    int32_t t32 = (int32_t)x;
    float f;
    asm volatile("fcvt.s.w %0, %1" : "=f"(f) : "r"(t32));
    return f;
  }
  return pie_i64_to_f32_cold(x);
}

static inline bool pie_align_scratch_16(void *buf, size_t bytes, uint8_t **out_ptr, size_t *out_avail) {
  if (!buf || bytes < 16) return false;
  uintptr_t raw = (uintptr_t)buf;
  uintptr_t al  = (raw + 15u) & ~(uintptr_t)15u;
  size_t lost   = (size_t)(al - raw);
  if (bytes <= lost) return false;
  *out_ptr   = (uint8_t *)al;
  *out_avail = bytes - lost;
  return true;
}

static inline PieRequantParams pie_make_requant_params(int32_t mult, int32_t shift) {
  PieRequantParams p;
  p.mult = mult;
  p.pad  = 0;
#ifdef REQUANT_SIMPLE_MUL_SHIFT
  int32_t rshift = (shift < 0) ? -shift : shift;
  p.left_shift = 0;
  p.r_hi_shift = (int8_t)rshift;
  p.right_ge_1 = (uint8_t)(rshift > 0);
  p.half       = (rshift > 0) ? (1LL << (rshift - 1)) : 0;
#else
  p.left_shift  = (int8_t)((shift > 0) ? shift : 0);
  int32_t right_shift = (shift > 0) ? 0 : -shift;
  int32_t total_shift = 31 + right_shift;
  p.half        = 1LL << (total_shift - 1);
  p.right_ge_1  = (uint8_t)(right_shift >= 1);
  p.r_hi_shift  = (int8_t)(p.right_ge_1 ? (right_shift - 1) : 0);
#endif
  return p;
}

static inline int32_t pie_apply_requant_i32(int32_t acc,
                                            const PieRequantParams *p,
                                            int32_t y_zp,
                                            int32_t out_min,
                                            int32_t out_max) {
#ifdef REQUANT_SIMPLE_MUL_SHIFT
  int64_t prod = (int64_t)acc * (int64_t)p->mult;
  int32_t scaled;
  if (__builtin_expect(p->right_ge_1, 1)) {
    prod += p->half + (prod >> 63);
    scaled = (int32_t)(prod >> p->r_hi_shift);
  } else {
    scaled = (int32_t)prod;
  }
#else
  int32_t scaled;
  if (__builtin_expect(p->right_ge_1, 1)) {
    int64_t prod = (int64_t)acc * (int64_t)p->mult;
    prod += p->half + (prod >> 63);
    scaled = ((int32_t)(prod >> 32)) >> p->r_hi_shift;
  } else {
    int64_t val  = ((int64_t)acc) << p->left_shift;
    int64_t prod = val * (int64_t)p->mult;
    prod += p->half + (prod >> 63);
    scaled = (int32_t)(prod >> 31);
  }
#endif
  int32_t res = scaled + y_zp;
  if (res < out_min) res = out_min;
  if (res > out_max) res = out_max;
  return res;
}

int32_t pie_apply_requant_i64_cold(int64_t acc,
                                   const PieRequantParams *p,
                                   int32_t y_zp,
                                   int32_t out_min,
                                   int32_t out_max);

static inline int32_t pie_apply_requant_i64(int64_t acc,
                                            const PieRequantParams *p,
                                            int32_t y_zp,
                                            int32_t out_min,
                                            int32_t out_max) {
  if (__builtin_expect((int64_t)(int32_t)acc == acc, 1)) {
    return pie_apply_requant_i32((int32_t)acc, p, y_zp, out_min, out_max);
  }
  return pie_apply_requant_i64_cold(acc, p, y_zp, out_min, out_max);
}

static inline int16_t pie_lut_lookup_s16(int32_t v, const int16_t *lut) {
  if (v < -32768) v = -32768;
  if (v >  32767) v =  32767;
  uint32_t u   = (uint32_t)(v + 32768);
  uint32_t idx = u >> 7;
  int32_t  rem = (int32_t)(u & 127u);
  int32_t  a   = lut[idx];
  int32_t  b   = lut[idx + 1];
  return (int16_t)(a + (((b - a) * rem) >> 7));
}

/* Single-element scalar epilogue helpers (used for tail channels / scalar fallback) */
static inline void pie_epilogue_store_scalar_s8(int64_t acc, int ch, const PieEpilogue *ep,
                                                void *out_base, size_t out_idx) {
  switch (ep->mode) {
    case PIE_EPILOGUE_INT: {
      PieRequantParams rp = pie_make_requant_params(ep->out_mult[ch], ep->out_shift[ch]);
      ((int8_t *)out_base)[out_idx] = (int8_t)pie_apply_requant_i64(acc, &rp, ep->out_zp, ep->out_min, ep->out_max);
      break;
    }
    case PIE_EPILOGUE_FSCALE: {
      int32_t v = pie_fpu_round_i32(pie_i64_to_f32(acc) * ep->fscale[ch]) + ep->out_zp;
      if (v < ep->out_min) v = ep->out_min;
      if (v > ep->out_max) v = ep->out_max;
      ((int8_t *)out_base)[out_idx] = (int8_t)v;
      break;
    }
    case PIE_EPILOGUE_LUT: {
      PieRequantParams rp = pie_make_requant_params(ep->out_mult[ch], ep->out_shift[ch]);
      int32_t lo = (ep->out_min < -128) ? -128 : ep->out_min;
      int32_t hi = (ep->out_max >  127) ?  127 : ep->out_max;
      int32_t v  = pie_apply_requant_i64(acc, &rp, ep->out_zp, lo, hi);
      ((int8_t *)out_base)[out_idx] = ((const int8_t *)ep->lut)[v + 128];
      break;
    }
    case PIE_EPILOGUE_FLUT: {
      int32_t lo = (ep->out_min < -128) ? -128 : ep->out_min;
      int32_t hi = (ep->out_max >  127) ?  127 : ep->out_max;
      int32_t v  = pie_fpu_round_i32(pie_i64_to_f32(acc) * ep->fscale[ch]) + ep->out_zp;
      if (v < lo) v = lo;
      if (v > hi) v = hi;
      ((int8_t *)out_base)[out_idx] = ((const int8_t *)ep->lut)[v + 128];
      break;
    }
    case PIE_EPILOGUE_F32: {
    float fv = pie_i64_to_f32(acc);
    ((float *)out_base)[out_idx] = ep->fbias ? fmaf(fv, ep->fscale[ch], ep->fbias[ch])
                                             : (fv * ep->fscale[ch]);
    break;
  }

    case PIE_EPILOGUE_DQ: {
      PieRequantParams rp = pie_make_requant_params(ep->out_mult[ch], ep->out_shift[ch]);
      int32_t q = pie_apply_requant_i64(acc, &rp, ep->out_zp, ep->out_min, ep->out_max);
      ((float *)out_base)[out_idx] = ep->y_scale * (float)(q - ep->out_zp);
      break;
    }
    case PIE_EPILOGUE_FSCALE_DQ: {
      int32_t q = pie_fpu_round_i32(pie_i64_to_f32(acc) * ep->fscale[ch]) + ep->out_zp;
      if (q < ep->out_min) q = ep->out_min;
      if (q > ep->out_max) q = ep->out_max;
      ((float *)out_base)[out_idx] = ep->y_scale * (float)(q - ep->out_zp);
      break;
    }
  }
}

static inline void pie_epilogue_store_scalar_u8(int64_t acc, int ch, const PieEpilogue *ep,
                                                void *out_base, size_t out_idx) {
  switch (ep->mode) {
    case PIE_EPILOGUE_INT: {
      PieRequantParams rp = pie_make_requant_params(ep->out_mult[ch], ep->out_shift[ch]);
      ((uint8_t *)out_base)[out_idx] = (uint8_t)pie_apply_requant_i64(acc, &rp, ep->out_zp, ep->out_min, ep->out_max);
      break;
    }
    case PIE_EPILOGUE_FSCALE: {
      int32_t v = pie_fpu_round_i32(pie_i64_to_f32(acc) * ep->fscale[ch]) + ep->out_zp;
      if (v < ep->out_min) v = ep->out_min;
      if (v > ep->out_max) v = ep->out_max;
      ((uint8_t *)out_base)[out_idx] = (uint8_t)v;
      break;
    }
    case PIE_EPILOGUE_LUT: {
      PieRequantParams rp = pie_make_requant_params(ep->out_mult[ch], ep->out_shift[ch]);
      int32_t lo = (ep->out_min < 0) ? 0 : ep->out_min;
      int32_t hi = (ep->out_max > 255) ? 255 : ep->out_max;
      int32_t v  = pie_apply_requant_i64(acc, &rp, ep->out_zp, lo, hi);
      ((uint8_t *)out_base)[out_idx] = ((const uint8_t *)ep->lut)[v];
      break;
    }
    case PIE_EPILOGUE_FLUT: {
      int32_t lo = (ep->out_min < 0) ? 0 : ep->out_min;
      int32_t hi = (ep->out_max > 255) ? 255 : ep->out_max;
      int32_t v  = pie_fpu_round_i32(pie_i64_to_f32(acc) * ep->fscale[ch]) + ep->out_zp;
      if (v < lo) v = lo;
      if (v > hi) v = hi;
      ((uint8_t *)out_base)[out_idx] = ((const uint8_t *)ep->lut)[v];
      break;
    }
    case PIE_EPILOGUE_F32: {
    float fv = pie_i64_to_f32(acc);
    ((float *)out_base)[out_idx] = ep->fbias ? fmaf(fv, ep->fscale[ch], ep->fbias[ch])
                                             : (fv * ep->fscale[ch]);
    break;
  }
    case PIE_EPILOGUE_DQ: {
      PieRequantParams rp = pie_make_requant_params(ep->out_mult[ch], ep->out_shift[ch]);
      int32_t q = pie_apply_requant_i64(acc, &rp, ep->out_zp, ep->out_min, ep->out_max);
      ((float *)out_base)[out_idx] = ep->y_scale * (float)(q - ep->out_zp);
      break;
    }
    case PIE_EPILOGUE_FSCALE_DQ: {
      int32_t q = pie_fpu_round_i32(pie_i64_to_f32(acc) * ep->fscale[ch]) + ep->out_zp;
      if (q < ep->out_min) q = ep->out_min;
      if (q > ep->out_max) q = ep->out_max;
      ((float *)out_base)[out_idx] = ep->y_scale * (float)(q - ep->out_zp);
      break;
    }
  }
}

static inline void pie_epilogue_store_scalar_s16(int64_t acc, int ch, const PieEpilogue *ep,
                                                 void *out_base, size_t out_idx) {
  switch (ep->mode) {
    case PIE_EPILOGUE_INT: {
      PieRequantParams rp = pie_make_requant_params(ep->out_mult[ch], ep->out_shift[ch]);
      ((int16_t *)out_base)[out_idx] = (int16_t)pie_apply_requant_i64(acc, &rp, ep->out_zp, ep->out_min, ep->out_max);
      break;
    }
    case PIE_EPILOGUE_FSCALE: {
      int32_t v = pie_fpu_round_i32(pie_i64_to_f32(acc) * ep->fscale[ch]) + ep->out_zp;
      if (v < ep->out_min) v = ep->out_min;
      if (v > ep->out_max) v = ep->out_max;
      ((int16_t *)out_base)[out_idx] = (int16_t)v;
      break;
    }
    case PIE_EPILOGUE_LUT: {
      PieRequantParams rp = pie_make_requant_params(ep->out_mult[ch], ep->out_shift[ch]);
      int32_t lo = (ep->out_min < -32768) ? -32768 : ep->out_min;
      int32_t hi = (ep->out_max >  32767) ?  32767 : ep->out_max;
      int32_t v  = pie_apply_requant_i64(acc, &rp, ep->out_zp, lo, hi);
      ((int16_t *)out_base)[out_idx] = pie_lut_lookup_s16(v, (const int16_t *)ep->lut);
      break;
    }
    case PIE_EPILOGUE_FLUT: {
      int32_t lo = (ep->out_min < -32768) ? -32768 : ep->out_min;
      int32_t hi = (ep->out_max >  32767) ?  32767 : ep->out_max;
      int32_t v  = pie_fpu_round_i32(pie_i64_to_f32(acc) * ep->fscale[ch]) + ep->out_zp;
      if (v < lo) v = lo;
      if (v > hi) v = hi;
      ((int16_t *)out_base)[out_idx] = pie_lut_lookup_s16(v, (const int16_t *)ep->lut);
      break;
    }
    case PIE_EPILOGUE_F32: {
    float fv = pie_i64_to_f32(acc);
    ((float *)out_base)[out_idx] = ep->fbias ? fmaf(fv, ep->fscale[ch], ep->fbias[ch])
                                             : (fv * ep->fscale[ch]);
    break;
  }
    case PIE_EPILOGUE_DQ: {
      PieRequantParams rp = pie_make_requant_params(ep->out_mult[ch], ep->out_shift[ch]);
      int32_t q = pie_apply_requant_i64(acc, &rp, ep->out_zp, ep->out_min, ep->out_max);
      ((float *)out_base)[out_idx] = ep->y_scale * (float)(q - ep->out_zp);
      break;
    }
    case PIE_EPILOGUE_FSCALE_DQ: {
      int32_t q = pie_fpu_round_i32(pie_i64_to_f32(acc) * ep->fscale[ch]) + ep->out_zp;
      if (q < ep->out_min) q = ep->out_min;
      if (q > ep->out_max) q = ep->out_max;
      ((float *)out_base)[out_idx] = ep->y_scale * (float)(q - ep->out_zp);
      break;
    }
  }
}

/* Shared Tile & PIE Assembly Kernels (implemented in esp32_p4_pie_common.c) */
bool pie_choose_tile_dims(int M, int K, int N,
                          size_t a_avail, size_t b_avail, size_t acc_avail,
                          int acc_bytes_per_elem, bool b_single_tile,
                          int *out_BM, int *out_BN, int *out_BK);

bool pie_choose_tile_dims_s16(int M, int K, int N,
                              size_t a_avail, size_t b_avail, size_t acc_avail,
                              bool b_single_tile,
                              int *out_BM, int *out_BN, int *out_BK);

int32_t  pie_sum_s8_aligned16(const int8_t *x, int chunks16);
uint32_t pie_sum_u8_aligned16(const uint8_t *x, int chunks16);
int32_t  pie_sum_s8(const int8_t *x, int len);
uint32_t pie_sum_u8(const uint8_t *x, int len);

int64_t  pie_sum_s16_aligned8(const int16_t *x, int chunks8);
int64_t  pie_sum_s16(const int16_t *x, int len);

void pie_sumb16_s8_packed(const int8_t *b_packed, int k_len, int32_t *sumb16_out);
void pie_sumb16_u8_packed(const uint8_t *b_packed, int k_len, uint32_t *sumb16_out);
void pie_sumb8_s16_packed(const int16_t *b_packed, int k_len, int64_t *sumb8_out);

void pie_transpose_4x16(const uint8_t *r0, const uint8_t *r1,
                        const uint8_t *r2, const uint8_t *r3,
                        uint8_t *dst16);
void pie_transpose_4x8_s16(const int16_t *r0, const int16_t *r1,
                           const int16_t *r2, const int16_t *r3,
                           int16_t *dst8);

void pie_gemm_mblk16_s8_vsmulas(const int8_t *a_sram, const int8_t *b_sram,
                                int32_t k16, int32_t m_cnt,
                                int32_t *acc_out, int32_t acc_stride_bytes);
void pie_gemm_mblk16_s8_acc_vsmulas(const int8_t *a_sram, const int8_t *b_sram,
                                    int32_t k16, int32_t m_cnt,
                                    int32_t *acc_out, int32_t acc_stride_bytes);
void pie_gemm_mblk16_u8_vsmulas(const uint8_t *a_sram, const uint8_t *b_sram,
                                int32_t k16, int32_t m_cnt,
                                uint32_t *acc_out, int32_t acc_stride_bytes);
void pie_gemm_mblk16_u8_acc_vsmulas(const uint8_t *a_sram, const uint8_t *b_sram,
                                    int32_t k16, int32_t m_cnt,
                                    uint32_t *acc_out, int32_t acc_stride_bytes);

void pie_gemm_mblk8_s16_vsmulas(const int16_t *a_sram, const int16_t *b_sram,
                                int32_t k8, int32_t m_cnt,
                                int64_t *acc_out, int32_t acc_stride_bytes);
void pie_gemm_mblk8_s16_acc_vsmulas(const int16_t *a_sram, const int16_t *b_sram,
                                    int32_t k8, int32_t m_cnt,
                                    int64_t *acc_out, int32_t acc_stride_bytes);

void pie_dw1d_tile16_s8(const int8_t *x_tile, const int8_t *w_tile, int k_len, int32_t *acc16_out);
void pie_dw1d_tile16_u8(const uint8_t *x_tile, const uint8_t *w_tile, int k_len, uint32_t *acc16_out);
void pie_dw1d_tile8_s16(const int16_t *x_tile, const int16_t *w_tile, int k_len, int64_t *acc8_out);

/* Fast Row Epilogues for NLC / MatMul (j = 0..n_cnt-1 across channels ch_start + j) */
void pie_epilogue_row_s8_i32(const int32_t *acc, const int64_t *col_const,
                             const PieRequantParams *rps, const float *fscale_panel,
                             int64_t row_const, int n_cnt, const PieEpilogue *ep,
                             void *out_base, size_t out_offset);
void pie_epilogue_row_u8_u32(const uint32_t *acc, const int64_t *col_const,
                             const PieRequantParams *rps, const float *fscale_panel,
                             int64_t row_const, int n_cnt, const PieEpilogue *ep,
                             void *out_base, size_t out_offset);
void pie_epilogue_row_s16_i64(const int64_t *acc, const int64_t *col_const,
                              const PieRequantParams *rps, const float *fscale_panel,
                              int64_t row_const, int n_cnt, const PieEpilogue *ep,
                              void *out_base, size_t out_offset);

/* Fast Row Epilogues for NCL Regime A (j = 0..n_cnt-1 across time steps for a single channel oc) */
void pie_epilogue_ncl_row_s8_i32(const int32_t *acc, const int64_t *col_const,
                                 const PieRequantParams *rp, float fscale_oc,
                                 int64_t row_const, int n_cnt, const PieEpilogue *ep,
                                 void *out_base, size_t out_offset);
void pie_epilogue_ncl_row_u8_u32(const uint32_t *acc, const int64_t *col_const,
                                 const PieRequantParams *rp, float fscale_oc,
                                 int64_t row_const, int n_cnt, const PieEpilogue *ep,
                                 void *out_base, size_t out_offset);
void pie_epilogue_ncl_row_s16_i64(const int64_t *acc, const int64_t *col_const,
                                  const PieRequantParams *rp, float fscale_oc,
                                  int64_t row_const, int n_cnt, const PieEpilogue *ep,
                                  void *out_base, size_t out_offset);


 void pie_dw2d_run16_s8(const int8_t *x_base, const int8_t *w_tile,
                       int kh_cnt, int kw_cnt,
                       int x_row_stride_bytes, int x_kw_stride_bytes, int x_ow_stride_bytes,
                       int ow_cnt, int32_t *acc_out);
void pie_dw2d_run16_u8(const uint8_t *x_base, const uint8_t *w_tile,
                       int kh_cnt, int kw_cnt,
                       int x_row_stride_bytes, int x_kw_stride_bytes, int x_ow_stride_bytes,
                       int ow_cnt, uint32_t *acc_out);
void pie_dw2d_run8_s16(const int16_t *x_base, const int16_t *w_tile,
                       int kh_cnt, int kw_cnt,
                       int x_row_stride_bytes, int x_kw_stride_bytes, int x_ow_stride_bytes,
                       int ow_cnt, int64_t *acc_out);

int64_t pie_gemv_bt_s8_xacc(const int8_t *a_aligned16, const int8_t *b_aligned16, int chunks16);
int64_t pie_gemv_bt_u8_xacc(const uint8_t *a_aligned16, const uint8_t *b_aligned16, int chunks16);                         

#ifdef __cplusplus
}
#endif

#endif /* ESP32_P4_PIE_COMMON_H */