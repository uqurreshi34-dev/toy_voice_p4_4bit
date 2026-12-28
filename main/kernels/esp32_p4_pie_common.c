#include "esp32_p4_pie_common.h"

__attribute__((aligned(16))) static const int8_t  kOnes16[16]  = {
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
__attribute__((aligned(16))) static const uint8_t kUOnes16[16] = {
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
__attribute__((aligned(16))) static const int16_t kOnes8_s16[8] = {
    1, 1, 1, 1, 1, 1, 1, 1};

__attribute__((noinline)) int32_t pie_apply_requant_i64_cold(int64_t acc,
                                                             const PieRequantParams *p,
                                                             int32_t y_zp,
                                                             int32_t out_min,
                                                             int32_t out_max) {
  if (acc == 0) {
    int32_t res = y_zp;
    if (res < out_min) res = out_min;
    if (res > out_max) res = out_max;
    return res;
  }

  bool neg = (acc < 0) ^ (p->mult < 0);
  uint64_t ua = (acc < 0) ? ((uint64_t)(-(acc + 1)) + 1ULL) : (uint64_t)acc;
  int64_t m64 = (int64_t)p->mult;
  uint64_t um = (m64 < 0) ? (uint64_t)(-m64) : (uint64_t)m64;

  uint64_t p_lo = (uint64_t)(uint32_t)ua * um;
  uint64_t p_hi = (uint64_t)(uint32_t)(ua >> 32) * um + (p_lo >> 32);
  uint32_t lo32 = (uint32_t)p_lo;

#ifdef REQUANT_SIMPLE_MUL_SHIFT
  int32_t net_rshift = p->right_ge_1 ? (int32_t)p->r_hi_shift : 0;
#else
  int32_t right_shift = p->right_ge_1 ? ((int32_t)p->r_hi_shift + 1) : 0;
  int32_t net_rshift  = 31 + right_shift - (int32_t)p->left_shift;
#endif

  uint64_t q_mag = 0;
  if (net_rshift <= 0) {
    int32_t lsh = -net_rshift;
    if ((p_hi >> 32) != 0 || lsh >= 63) {
      q_mag = (uint64_t)INT64_MAX;
    } else {
      uint64_t prod64 = (p_hi << 32) | lo32;
      q_mag = (prod64 > ((uint64_t)INT64_MAX >> lsh)) ? (uint64_t)INT64_MAX : (prod64 << lsh);
    }
  } else if (net_rshift < 32) {
    uint64_t add    = (uint64_t)lo32 + (1ULL << (net_rshift - 1));
    uint64_t hi_adj = p_hi + (add >> 32);
    uint32_t lo_adj = (uint32_t)add;
    if ((hi_adj >> (32 + net_rshift)) != 0) {
      q_mag = (uint64_t)INT64_MAX;
    } else {
      q_mag = (hi_adj << (32 - net_rshift)) | (lo_adj >> net_rshift);
    }
  } else if (net_rshift == 32) {
    q_mag = p_hi + ((lo32 >> 31) & 1u);
  } else if (net_rshift < 96) {
    int32_t  s       = net_rshift - 32;
    uint64_t half_hi = 1ULL << (s - 1);
    uint64_t hi_adj  = p_hi + half_hi;
    if (hi_adj < p_hi) {
      q_mag = (hi_adj >> s) | (1ULL << (64 - s));
    } else {
      q_mag = hi_adj >> s;
    }
  } else {
    q_mag = 0;
  }

  if (q_mag > (uint64_t)INT64_MAX) q_mag = (uint64_t)INT64_MAX;
  int64_t scaled = neg ? -(int64_t)q_mag : (int64_t)q_mag;
  int64_t res = scaled + y_zp;
  if (res < out_min) res = out_min;
  if (res > out_max) res = out_max;
  return (int32_t)res;
}

__attribute__((noinline)) float pie_i64_to_f32_cold(int64_t x) {
  uint64_t ux  = (x < 0) ? ((uint64_t)(-(x + 1)) + 1ULL) : (uint64_t)x;
  int      msb = 63 - __builtin_clzll(ux);
  int      sh  = msb - 25; /* msb >= 31, so sh >= 6 */
  uint32_t stk = ((ux & ((1ULL << sh) - 1ULL)) != 0ULL) ? 1u : 0u;
  int32_t  m26 = (int32_t)((uint32_t)(ux >> sh) | stk);
  if (x < 0) m26 = -m26;

  float f;
  asm volatile("fcvt.s.w %0, %1" : "=f"(f) : "r"(m26));
  uint32_t scale_bits = (uint32_t)(127 + sh) << 23;
  float    scale;
  memcpy(&scale, &scale_bits, sizeof(scale));
  return f * scale;
}

// old
// static inline bool pie_row_fits_i32(int64_t row_const, const int64_t *col_const, int n_cnt) {
//   if (row_const < -536870911LL || row_const > 536870911LL) return false;
//   for (int i = 0; i < n_cnt; i++) {
//     if (col_const[i] < -536870911LL || col_const[i] > 536870911LL) return false;
//   }
//   return true;
// }

static inline bool pie_fits_i30(int64_t v) {
  return ((uint64_t)v + 536870911ULL) <= 1073741822ULL;
}

static inline bool pie_row_fits_i32(int64_t row_const, const int64_t *col_const, int n_cnt) {
  if (__builtin_expect(!pie_fits_i30(row_const), 0)) return false;
  for (int i = 0; i < n_cnt; i++) {
    if (__builtin_expect(!pie_fits_i30(col_const[i]), 0)) return false;
  }
  return true;
}


static inline float pie_i32_to_f32(int32_t x) {
  float f;
  asm volatile("fcvt.s.w %0, %1" : "=f"(f) : "r"(x));
  return f;
}

bool pie_choose_tile_dims(int M, int K, int N,
                          size_t a_avail, size_t b_avail, size_t acc_avail,
                          int acc_bytes_per_elem, bool b_single_tile,
                          int *out_BM, int *out_BN, int *out_BK) {
  if (a_avail < 48 || b_avail < 288 || acc_avail < (size_t)(16 * acc_bytes_per_elem)) {
    return false;
  }
  int k_pad_tot = (K + 15) & ~15;
  int n_pad_tot = (N + 15) & ~15;
  int max_bn    = (n_pad_tot < 64) ? n_pad_tot : 64;

  uint64_t best_score = 0;
  int best_bm = 0, best_bn = 0, best_bk = 0;

  for (int bn = max_bn; bn >= 16; bn -= 16) {
    size_t b_cols = b_single_tile ? 16u : (size_t)bn;
    int bk = (int)(((b_avail - 32u) / b_cols) & ~(size_t)15u);
    if (bk > k_pad_tot) bk = k_pad_tot;
    if (bk > 512) bk = 512;
    if (bk < 16) continue;

    int bm_acc = (int)(acc_avail / ((size_t)bn * (size_t)acc_bytes_per_elem));
    int bm_a   = (int)((a_avail - 32u) / (size_t)bk);
    int bm     = (bm_acc < bm_a) ? bm_acc : bm_a;
    if (bm > M) bm = M;
    if (bm > 64) bm = 64;
    if (bm < 1) continue;

    uint64_t score = (uint64_t)bm * (uint64_t)bn * (uint64_t)bk;
    if (bk == k_pad_tot) score *= 2u;
    if (score > best_score) {
      best_score = score;
      best_bm = bm;
      best_bn = bn;
      best_bk = bk;
    }
  }
  if (best_score == 0) return false;
  *out_BM = best_bm;
  *out_BN = best_bn;
  *out_BK = best_bk;
  return true;
}

bool pie_choose_tile_dims_s16(int M, int K, int N,
                              size_t a_avail, size_t b_avail, size_t acc_avail,
                              bool b_single_tile,
                              int *out_BM, int *out_BN, int *out_BK) {
  if (a_avail < 48 || b_avail < 160 || acc_avail < 64) {
    return false;
  }
  int k_pad_tot = (K + 7) & ~7;
  int n_pad_tot = (N + 7) & ~7;
  int max_bn    = (n_pad_tot < 64) ? n_pad_tot : 64;

  uint64_t best_score = 0;
  int best_bm = 0, best_bn = 0, best_bk = 0;

  for (int bn = max_bn; bn >= 8; bn -= 8) {
    size_t b_cols = b_single_tile ? 8u : (size_t)bn;
    int bk = (int)(((b_avail - 32u) / (b_cols * sizeof(int16_t))) & ~(size_t)7u);
    if (bk > k_pad_tot) bk = k_pad_tot;
    if (bk > 512) bk = 512;
    if (bk < 8) continue;

    int bm_acc = (int)(acc_avail / ((size_t)bn * sizeof(int64_t)));
    int bm_a   = (int)((a_avail - 32u) / ((size_t)bk * sizeof(int16_t)));
    int bm     = (bm_acc < bm_a) ? bm_acc : bm_a;
    if (bm > M) bm = M;
    if (bm > 64) bm = 64;
    if (bm < 1) continue;

    uint64_t score = (uint64_t)bm * (uint64_t)bn * (uint64_t)bk;
    if (bk == k_pad_tot) score *= 2u;
    if (score > best_score) {
      best_score = score;
      best_bm = bm;
      best_bn = bn;
      best_bk = bk;
    }
  }
  if (best_score == 0) return false;
  *out_BM = best_bm;
  *out_BN = best_bn;
  *out_BK = best_bk;
  return true;
}

/* ============================================================================
 * PIE Sum, Transpose & Multiply-Accumulate Kernels (S8 / U8 / S16)
 * ============================================================================ */
__attribute__((noinline)) int32_t pie_sum_s8_aligned16(const int8_t *x, int chunks16) {
  __attribute__((aligned(16))) int32_t sum16[16];
  register const int8_t *r_x    asm("a0") = x;
  register const int8_t *r_ones asm("a1") = kOnes16;
  register int32_t       r_c4   asm("a2") = chunks16 >> 2;
  register int32_t       r_crem asm("a3") = chunks16 & 3;
  register int32_t      *r_out  asm("a4") = sum16;

  asm volatile(
    "esp.zero.qacc                          \n\t"
    "esp.vld.128.ip q6, %[ones], 0          \n\t"
    "beqz   %[c4], 10f                      \n\t"
    ".balign 4                              \n\t"
    ".option push                           \n\t"
    ".option norvc                          \n\t"
    "esp.lp.setup 0, %[c4], 5f              \n\t"
    "esp.vld.128.ip q0, %[x], 16            \n\t"
    "esp.vld.128.ip q1, %[x], 16            \n\t"
    "esp.vmulas.s8.qacc q0, q6              \n\t"
    "esp.vld.128.ip q0, %[x], 16            \n\t"
    "esp.vmulas.s8.qacc q1, q6              \n\t"
    "esp.vld.128.ip q1, %[x], 16            \n\t"
    "esp.vmulas.s8.qacc q0, q6              \n\t"
    "esp.vmulas.s8.qacc q1, q6              \n\t"
    "5:                                     \n\t"
    "nop                                    \n\t"
    ".option pop                            \n\t"
    "10:                                    \n\t"
    "beqz   %[crem], 20f                    \n\t"
    "11:                                    \n\t"
    "esp.vld.128.ip q0, %[x], 16            \n\t"
    "nop                                    \n\t"
    "esp.vmulas.s8.qacc q0, q6              \n\t"
    "addi   %[crem], %[crem], -1            \n\t"
    "bnez   %[crem], 11b                    \n\t"
    "20:                                    \n\t"
    "esp.st.qacc.l.l.128.ip %[out], 16      \n\t"
    "esp.st.qacc.l.h.128.ip %[out], 16      \n\t"
    "esp.st.qacc.h.l.128.ip %[out], 16      \n\t"
    "esp.st.qacc.h.h.128.ip %[out], 16      \n\t"
    : [x] "+&r"(r_x), [crem] "+&r"(r_crem), [out] "+&r"(r_out)
    : [ones] "r"(r_ones), [c4] "r"(r_c4)
    : "memory"
  );
  int32_t total = 0;
  for (int i = 0; i < 16; i++) total += sum16[i];
  return total;
}

__attribute__((noinline)) uint32_t pie_sum_u8_aligned16(const uint8_t *x, int chunks16) {
  __attribute__((aligned(16))) uint32_t sum16[16];
  register const uint8_t *r_x    asm("a0") = x;
  register const uint8_t *r_ones asm("a1") = kUOnes16;
  register int32_t        r_c4   asm("a2") = chunks16 >> 2;
  register int32_t        r_crem asm("a3") = chunks16 & 3;
  register uint32_t      *r_out  asm("a4") = sum16;

  asm volatile(
    "esp.zero.qacc                          \n\t"
    "esp.vld.128.ip q6, %[ones], 0          \n\t"
    "beqz   %[c4], 10f                      \n\t"
    ".balign 4                              \n\t"
    ".option push                           \n\t"
    ".option norvc                          \n\t"
    "esp.lp.setup 0, %[c4], 5f              \n\t"
    "esp.vld.128.ip q0, %[x], 16            \n\t"
    "esp.vld.128.ip q1, %[x], 16            \n\t"
    "esp.vmulas.u8.qacc q0, q6              \n\t"
    "esp.vld.128.ip q0, %[x], 16            \n\t"
    "esp.vmulas.u8.qacc q1, q6              \n\t"
    "esp.vld.128.ip q1, %[x], 16            \n\t"
    "esp.vmulas.u8.qacc q0, q6              \n\t"
    "esp.vmulas.u8.qacc q1, q6              \n\t"
    "5:                                     \n\t"
    "nop                                    \n\t"
    ".option pop                            \n\t"
    "10:                                    \n\t"
    "beqz   %[crem], 20f                    \n\t"
    "11:                                    \n\t"
    "esp.vld.128.ip q0, %[x], 16            \n\t"
    "nop                                    \n\t"
    "esp.vmulas.u8.qacc q0, q6              \n\t"
    "addi   %[crem], %[crem], -1            \n\t"
    "bnez   %[crem], 11b                    \n\t"
    "20:                                    \n\t"
    "esp.st.qacc.l.l.128.ip %[out], 16      \n\t"
    "esp.st.qacc.l.h.128.ip %[out], 16      \n\t"
    "esp.st.qacc.h.l.128.ip %[out], 16      \n\t"
    "esp.st.qacc.h.h.128.ip %[out], 16      \n\t"
    : [x] "+&r"(r_x), [crem] "+&r"(r_crem), [out] "+&r"(r_out)
    : [ones] "r"(r_ones), [c4] "r"(r_c4)
    : "memory"
  );
  uint32_t total = 0;
  for (int i = 0; i < 16; i++) total += sum16[i];
  return total;
}

__attribute__((noinline)) int64_t pie_sum_s16_aligned8(const int16_t *x, int chunks8) {
  __attribute__((aligned(16))) int64_t sum8[8];
  register const int16_t *r_x    asm("a0") = x;
  register const int16_t *r_ones asm("a1") = kOnes8_s16;
  register int32_t        r_c4   asm("a2") = chunks8 >> 2;
  register int32_t        r_crem asm("a3") = chunks8 & 3;
  register int64_t       *r_out  asm("a4") = sum8;

  asm volatile(
    "esp.zero.qacc                          \n\t"
    "esp.vld.128.ip q6, %[ones], 0          \n\t"
    "beqz   %[c4], 10f                      \n\t"
    ".balign 4                              \n\t"
    ".option push                           \n\t"
    ".option norvc                          \n\t"
    "esp.lp.setup 0, %[c4], 5f              \n\t"
    "esp.vld.128.ip q0, %[x], 16            \n\t"
    "esp.vld.128.ip q1, %[x], 16            \n\t"
    "esp.vmulas.s16.qacc q0, q6             \n\t"
    "esp.vld.128.ip q0, %[x], 16            \n\t"
    "esp.vmulas.s16.qacc q1, q6             \n\t"
    "esp.vld.128.ip q1, %[x], 16            \n\t"
    "esp.vmulas.s16.qacc q0, q6             \n\t"
    "esp.vmulas.s16.qacc q1, q6             \n\t"
    "5:                                     \n\t"
    "nop                                    \n\t"
    ".option pop                            \n\t"
    "10:                                    \n\t"
    "beqz   %[crem], 20f                    \n\t"
    "11:                                    \n\t"
    "esp.vld.128.ip q0, %[x], 16            \n\t"
    "nop                                    \n\t"
    "esp.vmulas.s16.qacc q0, q6             \n\t"
    "addi   %[crem], %[crem], -1            \n\t"
    "bnez   %[crem], 11b                    \n\t"
    "20:                                    \n\t"
    "esp.st.qacc.l.l.128.ip %[out], 16      \n\t"
    "esp.st.qacc.l.h.128.ip %[out], 16      \n\t"
    "esp.st.qacc.h.l.128.ip %[out], 16      \n\t"
    "esp.st.qacc.h.h.128.ip %[out], 16      \n\t"
    : [x] "+&r"(r_x), [crem] "+&r"(r_crem), [out] "+&r"(r_out)
    : [ones] "r"(r_ones), [c4] "r"(r_c4)
    : "memory"
  );
  int64_t total = 0;
  for (int i = 0; i < 8; i++) total += sum8[i];
  return total;
}

int32_t pie_sum_s8(const int8_t *x, int len) {
  int32_t total = 0;
  int i = 0;
  int head = (16 - (int)((uintptr_t)x & 15)) & 15;
  if (head > len) head = len;
  for (; i < head; i++) total += x[i];
  int chunks = (len - i) >> 4;
  if (chunks > 0) {
    total += pie_sum_s8_aligned16(x + i, chunks);
    i += chunks << 4;
  }
  for (; i < len; i++) total += x[i];
  return total;
}

uint32_t pie_sum_u8(const uint8_t *x, int len) {
  uint32_t total = 0;
  int i = 0;
  int head = (16 - (int)((uintptr_t)x & 15)) & 15;
  if (head > len) head = len;
  for (; i < head; i++) total += x[i];
  int chunks = (len - i) >> 4;
  if (chunks > 0) {
    total += pie_sum_u8_aligned16(x + i, chunks);
    i += chunks << 4;
  }
  for (; i < len; i++) total += x[i];
  return total;
}

int64_t pie_sum_s16(const int16_t *x, int len) {
  int64_t total = 0;
  int i = 0;
  if (((uintptr_t)x & 1u) == 0u) {
    int head = (8 - (int)(((uintptr_t)x >> 1) & 7)) & 7;
    if (head > len) head = len;
    for (; i < head; i++) total += x[i];
    int chunks = (len - i) >> 3;
    if (chunks > 0) {
      total += pie_sum_s16_aligned8(x + i, chunks);
      i += chunks << 3;
    }
  }
  for (; i < len; i++) total += x[i];
  return total;
}

__attribute__((noinline)) void pie_sumb16_s8_packed(
    const int8_t *b_packed, int k_len, int32_t *sumb16_out) {
  register const int8_t *r_one asm("a0") = kOnes16;
  register const int8_t *r_b   asm("a1") = b_packed;
  register int32_t       r_k4  asm("a2") = k_len >> 2;
  register int32_t       r_kr  asm("a3") = k_len & 3;
  register int32_t      *r_out asm("a4") = sumb16_out;

  asm volatile(
    "esp.zero.qacc                          \n\t"
    "esp.vld.128.ip q6, %[ones], 0          \n\t"
    "beqz   %[k4], 10f                      \n\t"
    ".balign 4                              \n\t"
    ".option push                           \n\t"
    ".option norvc                          \n\t"
    "esp.lp.setup 0, %[k4], 5f              \n\t"
    "esp.vld.128.ip q0, %[b], 16            \n\t"
    "esp.vld.128.ip q1, %[b], 16            \n\t"
    "esp.vmulas.s8.qacc q0, q6              \n\t"
    "esp.vld.128.ip q0, %[b], 16            \n\t"
    "esp.vmulas.s8.qacc q1, q6              \n\t"
    "esp.vld.128.ip q1, %[b], 16            \n\t"
    "esp.vmulas.s8.qacc q0, q6              \n\t"
    "esp.vmulas.s8.qacc q1, q6              \n\t"
    "5:                                     \n\t"
    "nop                                    \n\t"
    ".option pop                            \n\t"
    "10:                                    \n\t"
    "beqz   %[kr], 20f                      \n\t"
    "11:                                    \n\t"
    "esp.vld.128.ip q0, %[b], 16            \n\t"
    "nop                                    \n\t"
    "esp.vmulas.s8.qacc q0, q6              \n\t"
    "addi   %[kr], %[kr], -1                \n\t"
    "bnez   %[kr], 11b                      \n\t"
    "20:                                    \n\t"
    "esp.st.qacc.l.l.128.ip %[out], 16      \n\t"
    "esp.st.qacc.l.h.128.ip %[out], 16      \n\t"
    "esp.st.qacc.h.l.128.ip %[out], 16      \n\t"
    "esp.st.qacc.h.h.128.ip %[out], 16      \n\t"
    : [b] "+&r"(r_b), [kr] "+&r"(r_kr), [out] "+&r"(r_out)
    : [ones] "r"(r_one), [k4] "r"(r_k4)
    : "memory"
  );
}

__attribute__((noinline)) void pie_sumb16_u8_packed(
    const uint8_t *b_packed, int k_len, uint32_t *sumb16_out) {
  register const uint8_t *r_one asm("a0") = kUOnes16;
  register const uint8_t *r_b   asm("a1") = b_packed;
  register int32_t        r_k4  asm("a2") = k_len >> 2;
  register int32_t        r_kr  asm("a3") = k_len & 3;
  register uint32_t      *r_out asm("a4") = sumb16_out;

  asm volatile(
    "esp.zero.qacc                          \n\t"
    "esp.vld.128.ip q6, %[ones], 0          \n\t"
    "beqz   %[k4], 10f                      \n\t"
    ".balign 4                              \n\t"
    ".option push                           \n\t"
    ".option norvc                          \n\t"
    "esp.lp.setup 0, %[k4], 5f              \n\t"
    "esp.vld.128.ip q0, %[b], 16            \n\t"
    "esp.vld.128.ip q1, %[b], 16            \n\t"
    "esp.vmulas.u8.qacc q0, q6              \n\t"
    "esp.vld.128.ip q0, %[b], 16            \n\t"
    "esp.vmulas.u8.qacc q1, q6              \n\t"
    "esp.vld.128.ip q1, %[b], 16            \n\t"
    "esp.vmulas.u8.qacc q0, q6              \n\t"
    "esp.vmulas.u8.qacc q1, q6              \n\t"
    "5:                                     \n\t"
    "nop                                    \n\t"
    ".option pop                            \n\t"
    "10:                                    \n\t"
    "beqz   %[kr], 20f                      \n\t"
    "11:                                    \n\t"
    "esp.vld.128.ip q0, %[b], 16            \n\t"
    "nop                                    \n\t"
    "esp.vmulas.u8.qacc q0, q6              \n\t"
    "addi   %[kr], %[kr], -1                \n\t"
    "bnez   %[kr], 11b                      \n\t"
    "20:                                    \n\t"
    "esp.st.qacc.l.l.128.ip %[out], 16      \n\t"
    "esp.st.qacc.l.h.128.ip %[out], 16      \n\t"
    "esp.st.qacc.h.l.128.ip %[out], 16      \n\t"
    "esp.st.qacc.h.h.128.ip %[out], 16      \n\t"
    : [b] "+&r"(r_b), [kr] "+&r"(r_kr), [out] "+&r"(r_out)
    : [ones] "r"(r_one), [k4] "r"(r_k4)
    : "memory"
  );
}

__attribute__((noinline)) void pie_sumb8_s16_packed(
    const int16_t *b_packed, int k_len, int64_t *sumb8_out) {
  register const int16_t *r_one asm("a0") = kOnes8_s16;
  register const int16_t *r_b   asm("a1") = b_packed;
  register int32_t        r_k4  asm("a2") = k_len >> 2;
  register int32_t        r_kr  asm("a3") = k_len & 3;
  register int64_t       *r_out asm("a4") = sumb8_out;

  asm volatile(
    "esp.zero.qacc                          \n\t"
    "esp.vld.128.ip q6, %[ones], 0          \n\t"
    "beqz   %[k4], 10f                      \n\t"
    ".balign 4                              \n\t"
    ".option push                           \n\t"
    ".option norvc                          \n\t"
    "esp.lp.setup 0, %[k4], 5f              \n\t"
    "esp.vld.128.ip q0, %[b], 16            \n\t"
    "esp.vld.128.ip q1, %[b], 16            \n\t"
    "esp.vmulas.s16.qacc q0, q6             \n\t"
    "esp.vld.128.ip q0, %[b], 16            \n\t"
    "esp.vmulas.s16.qacc q1, q6             \n\t"
    "esp.vld.128.ip q1, %[b], 16            \n\t"
    "esp.vmulas.s16.qacc q0, q6             \n\t"
    "esp.vmulas.s16.qacc q1, q6             \n\t"
    "5:                                     \n\t"
    "nop                                    \n\t"
    ".option pop                            \n\t"
    "10:                                    \n\t"
    "beqz   %[kr], 20f                      \n\t"
    "11:                                    \n\t"
    "esp.vld.128.ip q0, %[b], 16            \n\t"
    "nop                                    \n\t"
    "esp.vmulas.s16.qacc q0, q6             \n\t"
    "addi   %[kr], %[kr], -1                \n\t"
    "bnez   %[kr], 11b                      \n\t"
    "20:                                    \n\t"
    "esp.st.qacc.l.l.128.ip %[out], 16      \n\t"
    "esp.st.qacc.l.h.128.ip %[out], 16      \n\t"
    "esp.st.qacc.h.l.128.ip %[out], 16      \n\t"
    "esp.st.qacc.h.h.128.ip %[out], 16      \n\t"
    : [b] "+&r"(r_b), [kr] "+&r"(r_kr), [out] "+&r"(r_out)
    : [ones] "r"(r_one), [k4] "r"(r_k4)
    : "memory"
  );
}

__attribute__((noinline)) void pie_transpose_4x16(
    const uint8_t *r0, const uint8_t *r1,
    const uint8_t *r2, const uint8_t *r3,
    uint8_t *dst16) {
  register const uint8_t *p0  asm("a0") = r0;
  register const uint8_t *p1  asm("a1") = r1;
  register const uint8_t *p2  asm("a2") = r2;
  register const uint8_t *p3  asm("a3") = r3;
  register uint8_t       *dst asm("a4") = dst16;

  asm volatile(
    "andi   t3, %[p0], 15                   \n\t"
    "andi   t4, %[p0], -16                  \n\t"
    "esp.vld.128.ip q0, t4, 16              \n\t"
    "beqz   t3, 1f                          \n\t"
    "esp.vld.128.ip q4, t4, 16              \n\t"
    "esp.movx.w.sar.bytes t3                \n\t"
    "esp.src.q q0, q0, q4                   \n\t"
    "1:                                     \n\t"
    "andi   t3, %[p1], 15                   \n\t"
    "andi   t4, %[p1], -16                  \n\t"
    "esp.vld.128.ip q1, t4, 16              \n\t"
    "beqz   t3, 2f                          \n\t"
    "esp.vld.128.ip q4, t4, 16              \n\t"
    "esp.movx.w.sar.bytes t3                \n\t"
    "esp.src.q q1, q1, q4                   \n\t"
    "2:                                     \n\t"
    "andi   t3, %[p2], 15                   \n\t"
    "andi   t4, %[p2], -16                  \n\t"
    "esp.vld.128.ip q2, t4, 16              \n\t"
    "beqz   t3, 3f                          \n\t"
    "esp.vld.128.ip q4, t4, 16              \n\t"
    "esp.movx.w.sar.bytes t3                \n\t"
    "esp.src.q q2, q2, q4                   \n\t"
    "3:                                     \n\t"
    "andi   t3, %[p3], 15                   \n\t"
    "andi   t4, %[p3], -16                  \n\t"
    "esp.vld.128.ip q3, t4, 16              \n\t"
    "beqz   t3, 4f                          \n\t"
    "esp.vld.128.ip q4, t4, 16              \n\t"
    "esp.movx.w.sar.bytes t3                \n\t"
    "esp.src.q q3, q3, q4                   \n\t"
    "4:                                     \n\t"
    "esp.vzip.8  q0, q1                     \n\t"
    "esp.vzip.8  q2, q3                     \n\t"
    "esp.vzip.16 q0, q2                     \n\t"
    "esp.vzip.16 q1, q3                     \n\t"
    "esp.movi.32.a q0, t3, 0                \n\t"
    "esp.movi.32.a q0, t4, 1                \n\t"
    "esp.movi.32.a q0, t5, 2                \n\t"
    "esp.movi.32.a q0, t6, 3                \n\t"
    "sw     t3,   0(%[dst])                 \n\t"
    "sw     t4,  16(%[dst])                 \n\t"
    "sw     t5,  32(%[dst])                 \n\t"
    "sw     t6,  48(%[dst])                 \n\t"
    "esp.movi.32.a q2, t3, 0                \n\t"
    "esp.movi.32.a q2, t4, 1                \n\t"
    "esp.movi.32.a q2, t5, 2                \n\t"
    "esp.movi.32.a q2, t6, 3                \n\t"
    "sw     t3,  64(%[dst])                 \n\t"
    "sw     t4,  80(%[dst])                 \n\t"
    "sw     t5,  96(%[dst])                 \n\t"
    "sw     t6, 112(%[dst])                 \n\t"
    "esp.movi.32.a q1, t3, 0                \n\t"
    "esp.movi.32.a q1, t4, 1                \n\t"
    "esp.movi.32.a q1, t5, 2                \n\t"
    "esp.movi.32.a q1, t6, 3                \n\t"
    "sw     t3, 128(%[dst])                 \n\t"
    "sw     t4, 144(%[dst])                 \n\t"
    "sw     t5, 160(%[dst])                 \n\t"
    "sw     t6, 176(%[dst])                 \n\t"
    "esp.movi.32.a q3, t3, 0                \n\t"
    "esp.movi.32.a q3, t4, 1                \n\t"
    "esp.movi.32.a q3, t5, 2                \n\t"
    "esp.movi.32.a q3, t6, 3                \n\t"
    "sw     t3, 192(%[dst])                 \n\t"
    "sw     t4, 208(%[dst])                 \n\t"
    "sw     t5, 224(%[dst])                 \n\t"
    "sw     t6, 240(%[dst])                 \n\t"
    :
    : [p0] "r"(p0), [p1] "r"(p1), [p2] "r"(p2), [p3] "r"(p3), [dst] "r"(dst)
    : "t3", "t4", "t5", "t6", "memory"
  );
}

/* dst8 must be 8-byte aligned; writes 8 rows x 4 int16_t cols at stride 16 bytes */
__attribute__((noinline)) void pie_transpose_4x8_s16(
    const int16_t *r0, const int16_t *r1,
    const int16_t *r2, const int16_t *r3,
    int16_t *dst8) {
  register const int16_t *p0  asm("a0") = r0;
  register const int16_t *p1  asm("a1") = r1;
  register const int16_t *p2  asm("a2") = r2;
  register const int16_t *p3  asm("a3") = r3;
  register int16_t       *dst asm("a4") = dst8;

  asm volatile(
    "andi   t3, %[p0], 15                   \n\t"
    "andi   t4, %[p0], -16                  \n\t"
    "esp.vld.128.ip q0, t4, 16              \n\t"
    "beqz   t3, 1f                          \n\t"
    "esp.vld.128.ip q4, t4, 16              \n\t"
    "esp.movx.w.sar.bytes t3                \n\t"
    "esp.src.q q0, q0, q4                   \n\t"
    "1:                                     \n\t"
    "andi   t3, %[p1], 15                   \n\t"
    "andi   t4, %[p1], -16                  \n\t"
    "esp.vld.128.ip q1, t4, 16              \n\t"
    "beqz   t3, 2f                          \n\t"
    "esp.vld.128.ip q4, t4, 16              \n\t"
    "esp.movx.w.sar.bytes t3                \n\t"
    "esp.src.q q1, q1, q4                   \n\t"
    "2:                                     \n\t"
    "andi   t3, %[p2], 15                   \n\t"
    "andi   t4, %[p2], -16                  \n\t"
    "esp.vld.128.ip q2, t4, 16              \n\t"
    "beqz   t3, 3f                          \n\t"
    "esp.vld.128.ip q4, t4, 16              \n\t"
    "esp.movx.w.sar.bytes t3                \n\t"
    "esp.src.q q2, q2, q4                   \n\t"
    "3:                                     \n\t"
    "andi   t3, %[p3], 15                   \n\t"
    "andi   t4, %[p3], -16                  \n\t"
    "esp.vld.128.ip q3, t4, 16              \n\t"
    "beqz   t3, 4f                          \n\t"
    "esp.vld.128.ip q4, t4, 16              \n\t"
    "esp.movx.w.sar.bytes t3                \n\t"
    "esp.src.q q3, q3, q4                   \n\t"
    "4:                                     \n\t"
    "esp.vzip.16 q0, q1                     \n\t"
    "esp.vzip.16 q2, q3                     \n\t"
    "esp.vzip.32 q0, q2                     \n\t"
    "esp.vzip.32 q1, q3                     \n\t"
    "esp.vst.l.64.ip q0, %[dst], 16         \n\t"
    "esp.vst.h.64.ip q0, %[dst], 16         \n\t"
    "esp.vst.l.64.ip q2, %[dst], 16         \n\t"
    "esp.vst.h.64.ip q2, %[dst], 16         \n\t"
    "esp.vst.l.64.ip q1, %[dst], 16         \n\t"
    "esp.vst.h.64.ip q1, %[dst], 16         \n\t"
    "esp.vst.l.64.ip q3, %[dst], 16         \n\t"
    "esp.vst.h.64.ip q3, %[dst], 16         \n\t"
    : [dst] "+&r"(dst)
    : [p0] "r"(p0), [p1] "r"(p1), [p2] "r"(p2), [p3] "r"(p3)
    : "t3", "t4", "memory"
  );
}

__attribute__((noinline)) void pie_gemm_mblk16_s8_vsmulas(
    const int8_t *a_sram, const int8_t *b_sram,
    int32_t k16, int32_t m_cnt,
    int32_t *acc_out, int32_t acc_stride_bytes) {
  register const int8_t *r_a   asm("a0") = a_sram;
  register const int8_t *r_b   asm("a1") = b_sram;
  register int32_t       r_k2  asm("a2") = k16 >> 1;
  register int32_t       r_m   asm("a3") = m_cnt;
  register int32_t      *r_acc asm("a4") = acc_out;
  register int32_t       r_ast asm("a5") = acc_stride_bytes - 48;
  register int32_t       r_k1  asm("a6") = k16 & 1;

  asm volatile(
    "mv     t4, %[b]                                        \n\t"
    "0:                                                     \n\t"
    "mv     %[b], t4                                        \n\t"
    "esp.zero.qacc                                          \n\t"
    "esp.vld.128.ip q0, %[b], 16                            \n\t"
    "esp.vld.128.ip q1, %[b], 16                            \n\t"
    "esp.vld.128.ip q6, %[a], 16                            \n\t"
    "beqz   %[k2], 10f                                      \n\t"
    ".balign 4                                              \n\t"
    ".option push                                           \n\t"
    ".option norvc                                          \n\t"
    "esp.lp.setup 0, %[k2], 5f                              \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q6, 0        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q6, 1        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q6, 2        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q6, 3        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q6, 4        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q6, 5        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q6, 6        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q6, 7        \n\t"
    "esp.vld.128.ip q7, %[a], 16                            \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q6, 8        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q6, 9        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q6, 10       \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q6, 11       \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q6, 12       \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q6, 13       \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q6, 14       \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q6, 15       \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q7, 0        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q7, 1        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q7, 2        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q7, 3        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q7, 4        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q7, 5        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q7, 6        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q7, 7        \n\t"
    "esp.vld.128.ip q6, %[a], 16                            \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q7, 8        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q7, 9        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q7, 10       \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q7, 11       \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q7, 12       \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q7, 13       \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q7, 14       \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q7, 15       \n\t"
    "5:                                                     \n\t"
    "nop                                                    \n\t"
    ".option pop                                            \n\t"
    "beqz   %[k1], 15f                                      \n\t"
    "10:                                                    \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q6, 0        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q6, 1        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q6, 2        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q6, 3        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q6, 4        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q6, 5        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q6, 6        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q6, 7        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q6, 8        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q6, 9        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q6, 10       \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q6, 11       \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q6, 12       \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q6, 13       \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q6, 14       \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q6, 15       \n\t"
    "j      20f                                             \n\t"
    "15:                                                    \n\t"
    "addi   %[a], %[a], -16                                 \n\t"
    "20:                                                    \n\t"
    "esp.st.qacc.l.l.128.ip %[acc], 16                      \n\t"
    "esp.st.qacc.l.h.128.ip %[acc], 16                      \n\t"
    "esp.st.qacc.h.l.128.ip %[acc], 16                      \n\t"
    "esp.st.qacc.h.h.128.ip %[acc], 0                       \n\t"
    "add    %[acc], %[acc], %[ast]                          \n\t"
    "addi   %[m_cnt], %[m_cnt], -1                          \n\t"
    "bnez   %[m_cnt], 0b                                    \n\t"
    : [a] "+&r"(r_a), [b] "+&r"(r_b), [m_cnt] "+&r"(r_m), [acc] "+&r"(r_acc)
    : [k2] "r"(r_k2), [k1] "r"(r_k1), [ast] "r"(r_ast)
    : "t4", "memory"
  );
}

__attribute__((noinline)) void pie_gemm_mblk16_s8_acc_vsmulas(
    const int8_t *a_sram, const int8_t *b_sram,
    int32_t k16, int32_t m_cnt,
    int32_t *acc_out, int32_t acc_stride_bytes) {
  register const int8_t *r_a   asm("a0") = a_sram;
  register const int8_t *r_b   asm("a1") = b_sram;
  register int32_t       r_k2  asm("a2") = k16 >> 1;
  register int32_t       r_m   asm("a3") = m_cnt;
  register int32_t      *r_acc asm("a4") = acc_out;
  register int32_t       r_ast asm("a5") = acc_stride_bytes - 48;
  register int32_t       r_k1  asm("a6") = k16 & 1;

  asm volatile(
    "mv     t4, %[b]                                        \n\t"
    "0:                                                     \n\t"
    "mv     %[b], t4                                        \n\t"
    "mv     t5, %[acc]                                      \n\t"
    "esp.ld.qacc.l.l.128.ip t5, 16                          \n\t"
    "esp.ld.qacc.l.h.128.ip t5, 16                          \n\t"
    "esp.ld.qacc.h.l.128.ip t5, 16                          \n\t"
    "esp.ld.qacc.h.h.128.ip t5, 0                           \n\t"
    "esp.vld.128.ip q0, %[b], 16                            \n\t"
    "esp.vld.128.ip q1, %[b], 16                            \n\t"
    "esp.vld.128.ip q6, %[a], 16                            \n\t"
    "beqz   %[k2], 10f                                      \n\t"
    ".balign 4                                              \n\t"
    ".option push                                           \n\t"
    ".option norvc                                          \n\t"
    "esp.lp.setup 0, %[k2], 5f                              \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q6, 0        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q6, 1        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q6, 2        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q6, 3        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q6, 4        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q6, 5        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q6, 6        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q6, 7        \n\t"
    "esp.vld.128.ip q7, %[a], 16                            \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q6, 8        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q6, 9        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q6, 10       \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q6, 11       \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q6, 12       \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q6, 13       \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q6, 14       \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q6, 15       \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q7, 0        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q7, 1        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q7, 2        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q7, 3        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q7, 4        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q7, 5        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q7, 6        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q7, 7        \n\t"
    "esp.vld.128.ip q6, %[a], 16                            \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q7, 8        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q7, 9        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q7, 10       \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q7, 11       \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q7, 12       \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q7, 13       \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q7, 14       \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q7, 15       \n\t"
    "5:                                                     \n\t"
    "nop                                                    \n\t"
    ".option pop                                            \n\t"
    "beqz   %[k1], 15f                                      \n\t"
    "10:                                                    \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q6, 0        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q6, 1        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q6, 2        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q6, 3        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q6, 4        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q6, 5        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q6, 6        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q6, 7        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q6, 8        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q6, 9        \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q6, 10       \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q6, 11       \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q6, 12       \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q6, 13       \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q0, %[b], q0, q6, 14       \n\t"
    "esp.vsmulas.s8.qacc.ld.incp q1, %[b], q1, q6, 15       \n\t"
    "j      20f                                             \n\t"
    "15:                                                    \n\t"
    "addi   %[a], %[a], -16                                 \n\t"
    "20:                                                    \n\t"
    "esp.st.qacc.l.l.128.ip %[acc], 16                      \n\t"
    "esp.st.qacc.l.h.128.ip %[acc], 16                      \n\t"
    "esp.st.qacc.h.l.128.ip %[acc], 16                      \n\t"
    "esp.st.qacc.h.h.128.ip %[acc], 0                       \n\t"
    "add    %[acc], %[acc], %[ast]                          \n\t"
    "addi   %[m_cnt], %[m_cnt], -1                          \n\t"
    "bnez   %[m_cnt], 0b                                    \n\t"
    : [a] "+&r"(r_a), [b] "+&r"(r_b), [m_cnt] "+&r"(r_m), [acc] "+&r"(r_acc)
    : [k2] "r"(r_k2), [k1] "r"(r_k1), [ast] "r"(r_ast)
    : "t4", "t5", "memory"
  );
}

__attribute__((noinline)) void pie_gemm_mblk16_u8_vsmulas(
    const uint8_t *a_sram, const uint8_t *b_sram,
    int32_t k16, int32_t m_cnt,
    uint32_t *acc_out, int32_t acc_stride_bytes) {
  register const uint8_t *r_a   asm("a0") = a_sram;
  register const uint8_t *r_b   asm("a1") = b_sram;
  register int32_t        r_k2  asm("a2") = k16 >> 1;
  register int32_t        r_m   asm("a3") = m_cnt;
  register uint32_t      *r_acc asm("a4") = acc_out;
  register int32_t        r_ast asm("a5") = acc_stride_bytes - 48;
  register int32_t        r_k1  asm("a6") = k16 & 1;

  asm volatile(
    "mv     t4, %[b]                                        \n\t"
    "0:                                                     \n\t"
    "mv     %[b], t4                                        \n\t"
    "esp.zero.qacc                                          \n\t"
    "esp.vld.128.ip q0, %[b], 16                            \n\t"
    "esp.vld.128.ip q1, %[b], 16                            \n\t"
    "esp.vld.128.ip q6, %[a], 16                            \n\t"
    "beqz   %[k2], 10f                                      \n\t"
    ".balign 4                                              \n\t"
    ".option push                                           \n\t"
    ".option norvc                                          \n\t"
    "esp.lp.setup 0, %[k2], 5f                              \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q6, 0        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q6, 1        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q6, 2        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q6, 3        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q6, 4        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q6, 5        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q6, 6        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q6, 7        \n\t"
    "esp.vld.128.ip q7, %[a], 16                            \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q6, 8        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q6, 9        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q6, 10       \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q6, 11       \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q6, 12       \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q6, 13       \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q6, 14       \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q6, 15       \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q7, 0        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q7, 1        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q7, 2        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q7, 3        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q7, 4        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q7, 5        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q7, 6        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q7, 7        \n\t"
    "esp.vld.128.ip q6, %[a], 16                            \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q7, 8        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q7, 9        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q7, 10       \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q7, 11       \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q7, 12       \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q7, 13       \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q7, 14       \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q7, 15       \n\t"
    "5:                                                     \n\t"
    "nop                                                    \n\t"
    ".option pop                                            \n\t"
    "beqz   %[k1], 15f                                      \n\t"
    "10:                                                    \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q6, 0        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q6, 1        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q6, 2        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q6, 3        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q6, 4        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q6, 5        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q6, 6        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q6, 7        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q6, 8        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q6, 9        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q6, 10       \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q6, 11       \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q6, 12       \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q6, 13       \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q6, 14       \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q6, 15       \n\t"
    "j      20f                                             \n\t"
    "15:                                                    \n\t"
    "addi   %[a], %[a], -16                                 \n\t"
    "20:                                                    \n\t"
    "esp.st.qacc.l.l.128.ip %[acc], 16                      \n\t"
    "esp.st.qacc.l.h.128.ip %[acc], 16                      \n\t"
    "esp.st.qacc.h.l.128.ip %[acc], 16                      \n\t"
    "esp.st.qacc.h.h.128.ip %[acc], 0                       \n\t"
    "add    %[acc], %[acc], %[ast]                          \n\t"
    "addi   %[m_cnt], %[m_cnt], -1                          \n\t"
    "bnez   %[m_cnt], 0b                                    \n\t"
    : [a] "+&r"(r_a), [b] "+&r"(r_b), [m_cnt] "+&r"(r_m), [acc] "+&r"(r_acc)
    : [k2] "r"(r_k2), [k1] "r"(r_k1), [ast] "r"(r_ast)
    : "t4", "memory"
  );
}

__attribute__((noinline)) void pie_gemm_mblk16_u8_acc_vsmulas(
    const uint8_t *a_sram, const uint8_t *b_sram,
    int32_t k16, int32_t m_cnt,
    uint32_t *acc_out, int32_t acc_stride_bytes) {
  register const uint8_t *r_a   asm("a0") = a_sram;
  register const uint8_t *r_b   asm("a1") = b_sram;
  register int32_t        r_k2  asm("a2") = k16 >> 1;
  register int32_t        r_m   asm("a3") = m_cnt;
  register uint32_t      *r_acc asm("a4") = acc_out;
  register int32_t        r_ast asm("a5") = acc_stride_bytes - 48;
  register int32_t        r_k1  asm("a6") = k16 & 1;

  asm volatile(
    "mv     t4, %[b]                                        \n\t"
    "0:                                                     \n\t"
    "mv     %[b], t4                                        \n\t"
    "mv     t5, %[acc]                                      \n\t"
    "esp.ld.qacc.l.l.128.ip t5, 16                          \n\t"
    "esp.ld.qacc.l.h.128.ip t5, 16                          \n\t"
    "esp.ld.qacc.h.l.128.ip t5, 16                          \n\t"
    "esp.ld.qacc.h.h.128.ip t5, 0                           \n\t"
    "esp.vld.128.ip q0, %[b], 16                            \n\t"
    "esp.vld.128.ip q1, %[b], 16                            \n\t"
    "esp.vld.128.ip q6, %[a], 16                            \n\t"
    "beqz   %[k2], 10f                                      \n\t"
    ".balign 4                                              \n\t"
    ".option push                                           \n\t"
    ".option norvc                                          \n\t"
    "esp.lp.setup 0, %[k2], 5f                              \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q6, 0        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q6, 1        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q6, 2        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q6, 3        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q6, 4        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q6, 5        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q6, 6        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q6, 7        \n\t"
    "esp.vld.128.ip q7, %[a], 16                            \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q6, 8        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q6, 9        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q6, 10       \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q6, 11       \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q6, 12       \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q6, 13       \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q6, 14       \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q6, 15       \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q7, 0        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q7, 1        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q7, 2        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q7, 3        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q7, 4        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q7, 5        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q7, 6        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q7, 7        \n\t"
    "esp.vld.128.ip q6, %[a], 16                            \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q7, 8        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q7, 9        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q7, 10       \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q7, 11       \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q7, 12       \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q7, 13       \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q7, 14       \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q7, 15       \n\t"
    "5:                                                     \n\t"
    "nop                                                    \n\t"
    ".option pop                                            \n\t"
    "beqz   %[k1], 15f                                      \n\t"
    "10:                                                    \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q6, 0        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q6, 1        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q6, 2        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q6, 3        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q6, 4        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q6, 5        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q6, 6        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q6, 7        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q6, 8        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q6, 9        \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q6, 10       \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q6, 11       \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q6, 12       \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q6, 13       \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q0, %[b], q0, q6, 14       \n\t"
    "esp.vsmulas.u8.qacc.ld.incp q1, %[b], q1, q6, 15       \n\t"
    "j      20f                                             \n\t"
    "15:                                                    \n\t"
    "addi   %[a], %[a], -16                                 \n\t"
    "20:                                                    \n\t"
    "esp.st.qacc.l.l.128.ip %[acc], 16                      \n\t"
    "esp.st.qacc.l.h.128.ip %[acc], 16                      \n\t"
    "esp.st.qacc.h.l.128.ip %[acc], 16                      \n\t"
    "esp.st.qacc.h.h.128.ip %[acc], 0                       \n\t"
    "add    %[acc], %[acc], %[ast]                          \n\t"
    "addi   %[m_cnt], %[m_cnt], -1                          \n\t"
    "bnez   %[m_cnt], 0b                                    \n\t"
    : [a] "+&r"(r_a), [b] "+&r"(r_b), [m_cnt] "+&r"(r_m), [acc] "+&r"(r_acc)
    : [k2] "r"(r_k2), [k1] "r"(r_k1), [ast] "r"(r_ast)
    : "t4", "t5", "memory"
  );
}

__attribute__((noinline)) void pie_gemm_mblk8_s16_vsmulas(
    const int16_t *a_sram, const int16_t *b_sram,
    int32_t k8, int32_t m_cnt,
    int64_t *acc_out, int32_t acc_stride_bytes) {
  register const int16_t *r_a   asm("a0") = a_sram;
  register const int16_t *r_b   asm("a1") = b_sram;
  register int32_t        r_k2  asm("a2") = k8 >> 1;
  register int32_t        r_m   asm("a3") = m_cnt;
  register int64_t       *r_acc asm("a4") = acc_out;
  register int32_t        r_ast asm("a5") = acc_stride_bytes - 48;
  register int32_t        r_k1  asm("a6") = k8 & 1;

  asm volatile(
    "mv     t4, %[b]                                        \n\t"
    "0:                                                     \n\t"
    "mv     %[b], t4                                        \n\t"
    "esp.zero.qacc                                          \n\t"
    "esp.vld.128.ip q0, %[b], 16                            \n\t"
    "esp.vld.128.ip q1, %[b], 16                            \n\t"
    "esp.vld.128.ip q6, %[a], 16                            \n\t"
    "beqz   %[k2], 10f                                      \n\t"
    ".balign 4                                              \n\t"
    ".option push                                           \n\t"
    ".option norvc                                          \n\t"
    "esp.lp.setup 0, %[k2], 5f                              \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q0, %[b], q0, q6, 0       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q1, %[b], q1, q6, 1       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q0, %[b], q0, q6, 2       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q1, %[b], q1, q6, 3       \n\t"
    "esp.vld.128.ip q7, %[a], 16                            \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q0, %[b], q0, q6, 4       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q1, %[b], q1, q6, 5       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q0, %[b], q0, q6, 6       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q1, %[b], q1, q6, 7       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q0, %[b], q0, q7, 0       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q1, %[b], q1, q7, 1       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q0, %[b], q0, q7, 2       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q1, %[b], q1, q7, 3       \n\t"
    "esp.vld.128.ip q6, %[a], 16                            \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q0, %[b], q0, q7, 4       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q1, %[b], q1, q7, 5       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q0, %[b], q0, q7, 6       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q1, %[b], q1, q7, 7       \n\t"
    "5:                                                     \n\t"
    "nop                                                    \n\t"
    ".option pop                                            \n\t"
    "beqz   %[k1], 15f                                      \n\t"
    "10:                                                    \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q0, %[b], q0, q6, 0       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q1, %[b], q1, q6, 1       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q0, %[b], q0, q6, 2       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q1, %[b], q1, q6, 3       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q0, %[b], q0, q6, 4       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q1, %[b], q1, q6, 5       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q0, %[b], q0, q6, 6       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q1, %[b], q1, q6, 7       \n\t"
    "j      20f                                             \n\t"
    "15:                                                    \n\t"
    "addi   %[a], %[a], -16                                 \n\t"
    "20:                                                    \n\t"
    "esp.st.qacc.l.l.128.ip %[acc], 16                      \n\t"
    "esp.st.qacc.l.h.128.ip %[acc], 16                      \n\t"
    "esp.st.qacc.h.l.128.ip %[acc], 16                      \n\t"
    "esp.st.qacc.h.h.128.ip %[acc], 0                       \n\t"
    "add    %[acc], %[acc], %[ast]                          \n\t"
    "addi   %[m_cnt], %[m_cnt], -1                          \n\t"
    "bnez   %[m_cnt], 0b                                    \n\t"
    : [a] "+&r"(r_a), [b] "+&r"(r_b), [m_cnt] "+&r"(r_m), [acc] "+&r"(r_acc)
    : [k2] "r"(r_k2), [k1] "r"(r_k1), [ast] "r"(r_ast)
    : "t4", "memory"
  );
}
__attribute__((noinline)) void pie_gemm_mblk8_s16_acc_vsmulas(
    const int16_t *a_sram, const int16_t *b_sram,
    int32_t k8, int32_t m_cnt,
    int64_t *acc_out, int32_t acc_stride_bytes) {
  register const int16_t *r_a   asm("a0") = a_sram;
  register const int16_t *r_b   asm("a1") = b_sram;
  register int32_t        r_k2  asm("a2") = k8 >> 1;
  register int32_t        r_m   asm("a3") = m_cnt;
  register int64_t       *r_acc asm("a4") = acc_out;
  register int32_t        r_ast asm("a5") = acc_stride_bytes - 48;
  register int32_t        r_k1  asm("a6") = k8 & 1;

  asm volatile(
    "mv     t4, %[b]                                        \n\t"
    "0:                                                     \n\t"
    "mv     %[b], t4                                        \n\t"
    "mv     t5, %[acc]                                      \n\t"
    "esp.ld.qacc.l.l.128.ip t5, 16                          \n\t"
    "esp.ld.qacc.l.h.128.ip t5, 16                          \n\t"
    "esp.ld.qacc.h.l.128.ip t5, 16                          \n\t"
    "esp.ld.qacc.h.h.128.ip t5, 0                           \n\t"
    "esp.vld.128.ip q0, %[b], 16                            \n\t"
    "esp.vld.128.ip q1, %[b], 16                            \n\t"
    "esp.vld.128.ip q6, %[a], 16                            \n\t"
    "beqz   %[k2], 10f                                      \n\t"
    ".balign 4                                              \n\t"
    ".option push                                           \n\t"
    ".option norvc                                          \n\t"
    "esp.lp.setup 0, %[k2], 5f                              \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q0, %[b], q0, q6, 0       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q1, %[b], q1, q6, 1       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q0, %[b], q0, q6, 2       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q1, %[b], q1, q6, 3       \n\t"
    "esp.vld.128.ip q7, %[a], 16                            \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q0, %[b], q0, q6, 4       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q1, %[b], q1, q6, 5       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q0, %[b], q0, q6, 6       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q1, %[b], q1, q6, 7       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q0, %[b], q0, q7, 0       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q1, %[b], q1, q7, 1       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q0, %[b], q0, q7, 2       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q1, %[b], q1, q7, 3       \n\t"
    "esp.vld.128.ip q6, %[a], 16                            \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q0, %[b], q0, q7, 4       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q1, %[b], q1, q7, 5       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q0, %[b], q0, q7, 6       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q1, %[b], q1, q7, 7       \n\t"
    "5:                                                     \n\t"
    "nop                                                    \n\t"
    ".option pop                                            \n\t"
    "beqz   %[k1], 15f                                      \n\t"
    "10:                                                    \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q0, %[b], q0, q6, 0       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q1, %[b], q1, q6, 1       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q0, %[b], q0, q6, 2       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q1, %[b], q1, q6, 3       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q0, %[b], q0, q6, 4       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q1, %[b], q1, q6, 5       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q0, %[b], q0, q6, 6       \n\t"
    "esp.vsmulas.s16.qacc.ld.incp q1, %[b], q1, q6, 7       \n\t"
    "j      20f                                             \n\t"
    "15:                                                    \n\t"
    "addi   %[a], %[a], -16                                 \n\t"
    "20:                                                    \n\t"
    "esp.st.qacc.l.l.128.ip %[acc], 16                      \n\t"
    "esp.st.qacc.l.h.128.ip %[acc], 16                      \n\t"
    "esp.st.qacc.h.l.128.ip %[acc], 16                      \n\t"
    "esp.st.qacc.h.h.128.ip %[acc], 0                       \n\t"
    "add    %[acc], %[acc], %[ast]                          \n\t"
    "addi   %[m_cnt], %[m_cnt], -1                          \n\t"
    "bnez   %[m_cnt], 0b                                    \n\t"
    : [a] "+&r"(r_a), [b] "+&r"(r_b), [m_cnt] "+&r"(r_m), [acc] "+&r"(r_acc)
    : [k2] "r"(r_k2), [k1] "r"(r_k1), [ast] "r"(r_ast)
    : "t4", "t5", "memory"
  );
}
__attribute__((noinline)) void pie_dw1d_tile16_s8(
    const int8_t *x_tile, const int8_t *w_tile, int k_len, int32_t *acc16_out) {
  register const int8_t *r_x   asm("a0") = x_tile;
  register const int8_t *r_w   asm("a1") = w_tile;
  register int32_t       r_k4  asm("a2") = k_len >> 2;
  register int32_t       r_kr  asm("a3") = k_len & 3;
  register int32_t      *r_acc asm("a4") = acc16_out;

  asm volatile(
    "esp.zero.qacc                          \n\t"
    "beqz   %[k4], 10f                      \n\t"
    ".balign 4                              \n\t"
    ".option push                           \n\t"
    ".option norvc                          \n\t"
    "esp.lp.setup 0, %[k4], 5f              \n\t"
    "esp.vld.128.ip q0, %[x], 16            \n\t"
    "esp.vld.128.ip q1, %[w], 16            \n\t"
    "esp.vld.128.ip q2, %[x], 16            \n\t"
    "esp.vld.128.ip q3, %[w], 16            \n\t"
    "esp.vmulas.s8.qacc q0, q1              \n\t"
    "esp.vld.128.ip q0, %[x], 16            \n\t"
    "esp.vld.128.ip q1, %[w], 16            \n\t"
    "esp.vmulas.s8.qacc q2, q3              \n\t"
    "esp.vld.128.ip q2, %[x], 16            \n\t"
    "esp.vld.128.ip q3, %[w], 16            \n\t"
    "esp.vmulas.s8.qacc q0, q1              \n\t"
    "esp.vmulas.s8.qacc q2, q3              \n\t"
    "5:                                     \n\t"
    "nop                                    \n\t"
    ".option pop                            \n\t"
    "10:                                    \n\t"
    "beqz   %[kr], 20f                      \n\t"
    "11:                                    \n\t"
    "esp.vld.128.ip q0, %[x], 16            \n\t"
    "esp.vld.128.ip q1, %[w], 16            \n\t"
    "nop                                    \n\t"
    "esp.vmulas.s8.qacc q0, q1              \n\t"
    "addi   %[kr], %[kr], -1                \n\t"
    "bnez   %[kr], 11b                      \n\t"
    "20:                                    \n\t"
    "esp.st.qacc.l.l.128.ip %[acc], 16      \n\t"
    "esp.st.qacc.l.h.128.ip %[acc], 16      \n\t"
    "esp.st.qacc.h.l.128.ip %[acc], 16      \n\t"
    "esp.st.qacc.h.h.128.ip %[acc], 16      \n\t"
    : [x] "+&r"(r_x), [w] "+&r"(r_w), [kr] "+&r"(r_kr), [acc] "+&r"(r_acc)
    : [k4] "r"(r_k4)
    : "memory"
  );
}

__attribute__((noinline)) void pie_dw1d_tile16_u8(
    const uint8_t *x_tile, const uint8_t *w_tile, int k_len, uint32_t *acc16_out) {
  register const uint8_t *r_x   asm("a0") = x_tile;
  register const uint8_t *r_w   asm("a1") = w_tile;
  register int32_t        r_k4  asm("a2") = k_len >> 2;
  register int32_t        r_kr  asm("a3") = k_len & 3;
  register uint32_t      *r_acc asm("a4") = acc16_out;

  asm volatile(
    "esp.zero.qacc                          \n\t"
    "beqz   %[k4], 10f                      \n\t"
    ".balign 4                              \n\t"
    ".option push                           \n\t"
    ".option norvc                          \n\t"
    "esp.lp.setup 0, %[k4], 5f              \n\t"
    "esp.vld.128.ip q0, %[x], 16            \n\t"
    "esp.vld.128.ip q1, %[w], 16            \n\t"
    "esp.vld.128.ip q2, %[x], 16            \n\t"
    "esp.vld.128.ip q3, %[w], 16            \n\t"
    "esp.vmulas.u8.qacc q0, q1              \n\t"
    "esp.vld.128.ip q0, %[x], 16            \n\t"
    "esp.vld.128.ip q1, %[w], 16            \n\t"
    "esp.vmulas.u8.qacc q2, q3              \n\t"
    "esp.vld.128.ip q2, %[x], 16            \n\t"
    "esp.vld.128.ip q3, %[w], 16            \n\t"
    "esp.vmulas.u8.qacc q0, q1              \n\t"
    "esp.vmulas.u8.qacc q2, q3              \n\t"
    "5:                                     \n\t"
    "nop                                    \n\t"
    ".option pop                            \n\t"
    "10:                                    \n\t"
    "beqz   %[kr], 20f                      \n\t"
    "11:                                    \n\t"
    "esp.vld.128.ip q0, %[x], 16            \n\t"
    "esp.vld.128.ip q1, %[w], 16            \n\t"
    "nop                                    \n\t"
    "esp.vmulas.u8.qacc q0, q1              \n\t"
    "addi   %[kr], %[kr], -1                \n\t"
    "bnez   %[kr], 11b                      \n\t"
    "20:                                    \n\t"
    "esp.st.qacc.l.l.128.ip %[acc], 16      \n\t"
    "esp.st.qacc.l.h.128.ip %[acc], 16      \n\t"
    "esp.st.qacc.h.l.128.ip %[acc], 16      \n\t"
    "esp.st.qacc.h.h.128.ip %[acc], 16      \n\t"
    : [x] "+&r"(r_x), [w] "+&r"(r_w), [kr] "+&r"(r_kr), [acc] "+&r"(r_acc)
    : [k4] "r"(r_k4)
    : "memory"
  );
}

__attribute__((noinline)) void pie_dw1d_tile8_s16(
    const int16_t *x_tile, const int16_t *w_tile, int k_len, int64_t *acc8_out) {
  register const int16_t *r_x   asm("a0") = x_tile;
  register const int16_t *r_w   asm("a1") = w_tile;
  register int32_t        r_k4  asm("a2") = k_len >> 2;
  register int32_t        r_kr  asm("a3") = k_len & 3;
  register int64_t       *r_acc asm("a4") = acc8_out;

  asm volatile(
    "esp.zero.qacc                          \n\t"
    "beqz   %[k4], 10f                      \n\t"
    ".balign 4                              \n\t"
    ".option push                           \n\t"
    ".option norvc                          \n\t"
    "esp.lp.setup 0, %[k4], 5f              \n\t"
    "esp.vld.128.ip q0, %[x], 16            \n\t"
    "esp.vld.128.ip q1, %[w], 16            \n\t"
    "esp.vld.128.ip q2, %[x], 16            \n\t"
    "esp.vld.128.ip q3, %[w], 16            \n\t"
    "esp.vmulas.s16.qacc q0, q1             \n\t"
    "esp.vld.128.ip q0, %[x], 16            \n\t"
    "esp.vld.128.ip q1, %[w], 16            \n\t"
    "esp.vmulas.s16.qacc q2, q3             \n\t"
    "esp.vld.128.ip q2, %[x], 16            \n\t"
    "esp.vld.128.ip q3, %[w], 16            \n\t"
    "esp.vmulas.s16.qacc q0, q1             \n\t"
    "esp.vmulas.s16.qacc q2, q3             \n\t"
    "5:                                     \n\t"
    "nop                                    \n\t"
    ".option pop                            \n\t"
    "10:                                    \n\t"
    "beqz   %[kr], 20f                      \n\t"
    "11:                                    \n\t"
    "esp.vld.128.ip q0, %[x], 16            \n\t"
    "esp.vld.128.ip q1, %[w], 16            \n\t"
    "nop                                    \n\t"
    "esp.vmulas.s16.qacc q0, q1             \n\t"
    "addi   %[kr], %[kr], -1                \n\t"
    "bnez   %[kr], 11b                      \n\t"
    "20:                                    \n\t"
    "esp.st.qacc.l.l.128.ip %[acc], 16      \n\t"
    "esp.st.qacc.l.h.128.ip %[acc], 16      \n\t"
    "esp.st.qacc.h.l.128.ip %[acc], 16      \n\t"
    "esp.st.qacc.h.h.128.ip %[acc], 16      \n\t"
    : [x] "+&r"(r_x), [w] "+&r"(r_w), [kr] "+&r"(r_kr), [acc] "+&r"(r_acc)
    : [k4] "r"(r_k4)
    : "memory"
  );
}



__attribute__((noinline)) void pie_dw2d_run16_s8(
    const int8_t *x_base, const int8_t *w_tile,
    int kh_cnt, int kw_cnt,
    int x_row_stride_bytes, int x_kw_stride_bytes, int x_ow_stride_bytes,
    int ow_cnt, int32_t *acc_out) {
  register const int8_t *r_x   asm("a0") = x_base;
  register const int8_t *r_w   asm("a1") = w_tile;
  register int32_t       r_ow  asm("a2") = ow_cnt;
  register int32_t      *r_acc asm("a3") = acc_out;
  register const int8_t *r_xp  asm("a4");
  register const int8_t *r_xr  asm("a5");

  asm volatile(
    "mv     t4, %[w]                        \n\t"
    "1:                                     \n\t"
    "mv     %[w], t4                        \n\t"
    "mv     %[xr], %[x]                     \n\t"
    "esp.zero.qacc                          \n\t"
    "mv     t0, %[kh]                       \n\t"
    "2:                                     \n\t"
    "mv     %[xp], %[xr]                    \n\t"
    "mv     t1, %[kw]                       \n\t"
    "3:                                     \n\t"
    "esp.vld.128.ip q0, %[xp], 0            \n\t"
    "esp.vld.128.ip q1, %[w], 16            \n\t"
    "add    %[xp], %[xp], %[kw_str]         \n\t"
    "esp.vmulas.s8.qacc q0, q1              \n\t"
    "addi   t1, t1, -1                      \n\t"
    "bnez   t1, 3b                          \n\t"
    "add    %[xr], %[xr], %[r_str]          \n\t"
    "addi   t0, t0, -1                      \n\t"
    "bnez   t0, 2b                          \n\t"
    "esp.st.qacc.l.l.128.ip %[acc], 16      \n\t"
    "esp.st.qacc.l.h.128.ip %[acc], 16      \n\t"
    "esp.st.qacc.h.l.128.ip %[acc], 16      \n\t"
    "esp.st.qacc.h.h.128.ip %[acc], 16      \n\t"
    "add    %[x], %[x], %[ow_str]           \n\t"
    "addi   %[ow], %[ow], -1                \n\t"
    "bnez   %[ow], 1b                       \n\t"
    : [x] "+&r"(r_x), [w] "+&r"(r_w), [ow] "+&r"(r_ow), [acc] "+&r"(r_acc),
      [xp] "=&r"(r_xp), [xr] "=&r"(r_xr)
    : [kh] "r"(kh_cnt), [kw] "r"(kw_cnt),
      [r_str] "r"(x_row_stride_bytes), [kw_str] "r"(x_kw_stride_bytes), [ow_str] "r"(x_ow_stride_bytes)
    : "t0", "t1", "t4", "memory"
  );
}

__attribute__((noinline)) void pie_dw2d_run16_u8(
    const uint8_t *x_base, const uint8_t *w_tile,
    int kh_cnt, int kw_cnt,
    int x_row_stride_bytes, int x_kw_stride_bytes, int x_ow_stride_bytes,
    int ow_cnt, uint32_t *acc_out) {
  register const uint8_t *r_x   asm("a0") = x_base;
  register const uint8_t *r_w   asm("a1") = w_tile;
  register int32_t        r_ow  asm("a2") = ow_cnt;
  register uint32_t      *r_acc asm("a3") = acc_out;
  register const uint8_t *r_xp  asm("a4");
  register const uint8_t *r_xr  asm("a5");

  asm volatile(
    "mv     t4, %[w]                        \n\t"
    "1:                                     \n\t"
    "mv     %[w], t4                        \n\t"
    "mv     %[xr], %[x]                     \n\t"
    "esp.zero.qacc                          \n\t"
    "mv     t0, %[kh]                       \n\t"
    "2:                                     \n\t"
    "mv     %[xp], %[xr]                    \n\t"
    "mv     t1, %[kw]                       \n\t"
    "3:                                     \n\t"
    "esp.vld.128.ip q0, %[xp], 0            \n\t"
    "esp.vld.128.ip q1, %[w], 16            \n\t"
    "add    %[xp], %[xp], %[kw_str]         \n\t"
    "esp.vmulas.u8.qacc q0, q1              \n\t"
    "addi   t1, t1, -1                      \n\t"
    "bnez   t1, 3b                          \n\t"
    "add    %[xr], %[xr], %[r_str]          \n\t"
    "addi   t0, t0, -1                      \n\t"
    "bnez   t0, 2b                          \n\t"
    "esp.st.qacc.l.l.128.ip %[acc], 16      \n\t"
    "esp.st.qacc.l.h.128.ip %[acc], 16      \n\t"
    "esp.st.qacc.h.l.128.ip %[acc], 16      \n\t"
    "esp.st.qacc.h.h.128.ip %[acc], 16      \n\t"
    "add    %[x], %[x], %[ow_str]           \n\t"
    "addi   %[ow], %[ow], -1                \n\t"
    "bnez   %[ow], 1b                       \n\t"
    : [x] "+&r"(r_x), [w] "+&r"(r_w), [ow] "+&r"(r_ow), [acc] "+&r"(r_acc),
      [xp] "=&r"(r_xp), [xr] "=&r"(r_xr)
    : [kh] "r"(kh_cnt), [kw] "r"(kw_cnt),
      [r_str] "r"(x_row_stride_bytes), [kw_str] "r"(x_kw_stride_bytes), [ow_str] "r"(x_ow_stride_bytes)
    : "t0", "t1", "t4", "memory"
  );
}

__attribute__((noinline)) void pie_dw2d_run8_s16(
    const int16_t *x_base, const int16_t *w_tile,
    int kh_cnt, int kw_cnt,
    int x_row_stride_bytes, int x_kw_stride_bytes, int x_ow_stride_bytes,
    int ow_cnt, int64_t *acc_out) {
  register const int16_t *r_x   asm("a0") = x_base;
  register const int16_t *r_w   asm("a1") = w_tile;
  register int32_t        r_ow  asm("a2") = ow_cnt;
  register int64_t       *r_acc asm("a3") = acc_out;
  register const int16_t *r_xp  asm("a4");
  register const int16_t *r_xr  asm("a5");

  asm volatile(
    "mv     t4, %[w]                        \n\t"
    "1:                                     \n\t"
    "mv     %[w], t4                        \n\t"
    "mv     %[xr], %[x]                     \n\t"
    "esp.zero.qacc                          \n\t"
    "mv     t0, %[kh]                       \n\t"
    "2:                                     \n\t"
    "mv     %[xp], %[xr]                    \n\t"
    "mv     t1, %[kw]                       \n\t"
    "3:                                     \n\t"
    "esp.vld.128.ip q0, %[xp], 0            \n\t"
    "esp.vld.128.ip q1, %[w], 16            \n\t"
    "add    %[xp], %[xp], %[kw_str]         \n\t"
    "esp.vmulas.s16.qacc q0, q1             \n\t"
    "addi   t1, t1, -1                      \n\t"
    "bnez   t1, 3b                          \n\t"
    "add    %[xr], %[xr], %[r_str]          \n\t"
    "addi   t0, t0, -1                      \n\t"
    "bnez   t0, 2b                          \n\t"
    "esp.st.qacc.l.l.128.ip %[acc], 16      \n\t"
    "esp.st.qacc.l.h.128.ip %[acc], 16      \n\t"
    "esp.st.qacc.h.l.128.ip %[acc], 16      \n\t"
    "esp.st.qacc.h.h.128.ip %[acc], 16      \n\t"
    "add    %[x], %[x], %[ow_str]           \n\t"
    "addi   %[ow], %[ow], -1                \n\t"
    "bnez   %[ow], 1b                       \n\t"
    : [x] "+&r"(r_x), [w] "+&r"(r_w), [ow] "+&r"(r_ow), [acc] "+&r"(r_acc),
      [xp] "=&r"(r_xp), [xr] "=&r"(r_xr)
    : [kh] "r"(kh_cnt), [kw] "r"(kw_cnt),
      [r_str] "r"(x_row_stride_bytes), [kw_str] "r"(x_kw_stride_bytes), [ow_str] "r"(x_ow_stride_bytes)
    : "t0", "t1", "t4", "memory"
  );
}

__attribute__((noinline)) int64_t pie_gemv_bt_s8_xacc(
    const int8_t *a_aligned16, const int8_t *b_aligned16, int chunks16) {
  register const int8_t *r_a    asm("a0") = a_aligned16;
  register const int8_t *r_b    asm("a1") = b_aligned16;
  register int32_t       r_c4   asm("a2") = chunks16 >> 2;
  register int32_t       r_crem asm("a3") = chunks16 & 3;
  register int32_t       r_lo   asm("a4");
  register int32_t       r_hi   asm("a5");

  asm volatile(
    "esp.zero.xacc                          \n\t"
    "beqz   %[c4], 10f                      \n\t"
    ".balign 4                              \n\t"
    ".option push                           \n\t"
    ".option norvc                          \n\t"
    "esp.lp.setup 0, %[c4], 5f              \n\t"
    "esp.vld.128.ip q0, %[a], 16            \n\t"
    "esp.vld.128.ip q1, %[b], 16            \n\t"
    "esp.vld.128.ip q2, %[a], 16            \n\t"
    "esp.vld.128.ip q3, %[b], 16            \n\t"
    "esp.vmulas.s8.xacc q0, q1              \n\t"
    "esp.vld.128.ip q0, %[a], 16            \n\t"
    "esp.vld.128.ip q1, %[b], 16            \n\t"
    "esp.vmulas.s8.xacc q2, q3              \n\t"
    "esp.vld.128.ip q2, %[a], 16            \n\t"
    "esp.vld.128.ip q3, %[b], 16            \n\t"
    "esp.vmulas.s8.xacc q0, q1              \n\t"
    "esp.vmulas.s8.xacc q2, q3              \n\t"
    "5:                                     \n\t"
    "nop                                    \n\t"
    ".option pop                            \n\t"
    "10:                                    \n\t"
    "beqz   %[crem], 20f                    \n\t"
    "11:                                    \n\t"
    "esp.vld.128.ip q0, %[a], 16            \n\t"
    "esp.vld.128.ip q1, %[b], 16            \n\t"
    "nop                                    \n\t"
    "esp.vmulas.s8.xacc q0, q1              \n\t"
    "addi   %[crem], %[crem], -1            \n\t"
    "bnez   %[crem], 11b                    \n\t"
    "20:                                    \n\t"
    "esp.movx.r.xacc.l %[lo]                \n\t"
    "esp.movx.r.xacc.h %[hi]                \n\t"
    : [a] "+&r"(r_a), [b] "+&r"(r_b), [crem] "+&r"(r_crem),
      [lo] "=r"(r_lo), [hi] "=r"(r_hi)
    : [c4] "r"(r_c4)
    : "memory"
  );
  int32_t hi_s = (int32_t)(r_hi << 24) >> 24;
  return ((int64_t)hi_s << 32) | (uint32_t)r_lo;
}

__attribute__((noinline)) int64_t pie_gemv_bt_u8_xacc(
    const uint8_t *a_aligned16, const uint8_t *b_aligned16, int chunks16) {
  register const uint8_t *r_a    asm("a0") = a_aligned16;
  register const uint8_t *r_b    asm("a1") = b_aligned16;
  register int32_t        r_c4   asm("a2") = chunks16 >> 2;
  register int32_t        r_crem asm("a3") = chunks16 & 3;
  register int32_t        r_lo   asm("a4");
  register int32_t        r_hi   asm("a5");

  asm volatile(
    "esp.zero.xacc                          \n\t"
    "beqz   %[c4], 10f                      \n\t"
    ".balign 4                              \n\t"
    ".option push                           \n\t"
    ".option norvc                          \n\t"
    "esp.lp.setup 0, %[c4], 5f              \n\t"
    "esp.vld.128.ip q0, %[a], 16            \n\t"
    "esp.vld.128.ip q1, %[b], 16            \n\t"
    "esp.vld.128.ip q2, %[a], 16            \n\t"
    "esp.vld.128.ip q3, %[b], 16            \n\t"
    "esp.vmulas.u8.xacc q0, q1              \n\t"
    "esp.vld.128.ip q0, %[a], 16            \n\t"
    "esp.vld.128.ip q1, %[b], 16            \n\t"
    "esp.vmulas.u8.xacc q2, q3              \n\t"
    "esp.vld.128.ip q2, %[a], 16            \n\t"
    "esp.vld.128.ip q3, %[b], 16            \n\t"
    "esp.vmulas.u8.xacc q0, q1              \n\t"
    "esp.vmulas.u8.xacc q2, q3              \n\t"
    "5:                                     \n\t"
    "nop                                    \n\t"
    ".option pop                            \n\t"
    "10:                                    \n\t"
    "beqz   %[crem], 20f                    \n\t"
    "11:                                    \n\t"
    "esp.vld.128.ip q0, %[a], 16            \n\t"
    "esp.vld.128.ip q1, %[b], 16            \n\t"
    "nop                                    \n\t"
    "esp.vmulas.u8.xacc q0, q1              \n\t"
    "addi   %[crem], %[crem], -1            \n\t"
    "bnez   %[crem], 11b                    \n\t"
    "20:                                    \n\t"
    "esp.movx.r.xacc.l %[lo]                \n\t"
    "esp.movx.r.xacc.h %[hi]                \n\t"
    : [a] "+&r"(r_a), [b] "+&r"(r_b), [crem] "+&r"(r_crem),
      [lo] "=r"(r_lo), [hi] "=r"(r_hi)
    : [c4] "r"(r_c4)
    : "memory"
  );
  return ((int64_t)(uint32_t)r_hi << 32) | (uint32_t)r_lo;
}


static inline int32_t pie_requant_i32_rge1(int32_t acc, const PieRequantParams *p,
                                           int32_t y_zp, int32_t out_min, int32_t out_max) {
#ifdef REQUANT_SIMPLE_MUL_SHIFT
  int64_t prod = (int64_t)acc * (int64_t)p->mult;
  prod += p->half + (prod >> 63);
  int32_t res = (int32_t)(prod >> p->r_hi_shift) + y_zp;
#else
  int64_t prod = (int64_t)acc * (int64_t)p->mult;
  prod += p->half + (prod >> 63);
  int32_t res = (((int32_t)(prod >> 32)) >> p->r_hi_shift) + y_zp;
#endif
  if (res < out_min) res = out_min;
  if (res > out_max) res = out_max;
  return res;
}
/* ============================================================================
 * Row Epilogue Kernels (All 7 Modes: INT, LUT, FLUT, FSCALE, F32, DQ, FSCALE_DQ)
 * ============================================================================ */
__attribute__((noinline)) void pie_epilogue_row_s8_i32(
    const int32_t *acc, const int64_t *col_const,
    const PieRequantParams *rps, const float *fscale_panel,
    int64_t row_const, int n_cnt, const PieEpilogue *ep,
    void *out_base, size_t out_offset) {
  const int32_t out_zp  = ep->out_zp;
  const int32_t out_min = ep->out_min;
  const int32_t out_max = ep->out_max;
  const bool can_i32 = pie_row_fits_i32(row_const, col_const, n_cnt);
  const int32_t row32 = (int32_t)row_const;
  int j = 0;

  switch (ep->mode) {
    // case PIE_EPILOGUE_INT: {
    //   int8_t *out_ptr = (int8_t *)out_base + out_offset;
    //   if (can_i32 && ((uintptr_t)out_ptr & 3) == 0) {
    //     uint32_t *o32 = (uint32_t *)out_ptr;
    //     for (; j + 4 <= n_cnt; j += 4) {
    //       uint32_t b0 = (uint8_t)(int8_t)pie_apply_requant_i32(acc[j + 0] + (int32_t)col_const[j + 0] + row32, &rps[j + 0], out_zp, out_min, out_max);
    //       uint32_t b1 = (uint8_t)(int8_t)pie_apply_requant_i32(acc[j + 1] + (int32_t)col_const[j + 1] + row32, &rps[j + 1], out_zp, out_min, out_max);
    //       uint32_t b2 = (uint8_t)(int8_t)pie_apply_requant_i32(acc[j + 2] + (int32_t)col_const[j + 2] + row32, &rps[j + 2], out_zp, out_min, out_max);
    //       uint32_t b3 = (uint8_t)(int8_t)pie_apply_requant_i32(acc[j + 3] + (int32_t)col_const[j + 3] + row32, &rps[j + 3], out_zp, out_min, out_max);
    //       o32[j >> 2] = b0 | (b1 << 8) | (b2 << 16) | (b3 << 24);
    //     }
    //   }
    //   for (; j < n_cnt; j++) {
    //     out_ptr[j] = (int8_t)(can_i32
    //       ? pie_apply_requant_i32(acc[j] + (int32_t)col_const[j] + row32, &rps[j], out_zp, out_min, out_max)
    //       : pie_apply_requant_i64((int64_t)acc[j] + col_const[j] + row_const, &rps[j], out_zp, out_min, out_max));
    //   }
    //   break;
    // }


    case PIE_EPILOGUE_INT: {
      int8_t *out_ptr = (int8_t *)out_base + out_offset;
      if (can_i32 && ((uintptr_t)out_ptr & 3) == 0) {
        uint32_t *o32 = (uint32_t *)out_ptr;
        for (; j + 4 <= n_cnt; j += 4) {
          int32_t t0 = acc[j + 0] + (int32_t)col_const[j + 0] + row32;
          int32_t t1 = acc[j + 1] + (int32_t)col_const[j + 1] + row32;
          int32_t t2 = acc[j + 2] + (int32_t)col_const[j + 2] + row32;
          int32_t t3 = acc[j + 3] + (int32_t)col_const[j + 3] + row32;
          int32_t r0, r1, r2, r3;
          if (__builtin_expect((rps[j + 0].right_ge_1 & rps[j + 1].right_ge_1 &
                                rps[j + 2].right_ge_1 & rps[j + 3].right_ge_1) != 0, 1)) {
            #ifdef REQUANT_SIMPLE_MUL_SHIFT
              int64_t p0 = (int64_t)t0 * rps[j + 0].mult; p0 += rps[j + 0].half + (p0 >> 63); r0 = (int32_t)(p0 >> rps[j + 0].r_hi_shift) + out_zp;
              int64_t p1 = (int64_t)t1 * rps[j + 1].mult; p1 += rps[j + 1].half + (p1 >> 63); r1 = (int32_t)(p1 >> rps[j + 1].r_hi_shift) + out_zp;
              int64_t p2 = (int64_t)t2 * rps[j + 2].mult; p2 += rps[j + 2].half + (p2 >> 63); r2 = (int32_t)(p2 >> rps[j + 2].r_hi_shift) + out_zp;
              int64_t p3 = (int64_t)t3 * rps[j + 3].mult; p3 += rps[j + 3].half + (p3 >> 63); r3 = (int32_t)(p3 >> rps[j + 3].r_hi_shift) + out_zp;
            #else
              int64_t p0 = (int64_t)t0 * rps[j + 0].mult; p0 += rps[j + 0].half + (p0 >> 63); r0 = (((int32_t)(p0 >> 32)) >> rps[j + 0].r_hi_shift) + out_zp;
              int64_t p1 = (int64_t)t1 * rps[j + 1].mult; p1 += rps[j + 1].half + (p1 >> 63); r1 = (((int32_t)(p1 >> 32)) >> rps[j + 1].r_hi_shift) + out_zp;
              int64_t p2 = (int64_t)t2 * rps[j + 2].mult; p2 += rps[j + 2].half + (p2 >> 63); r2 = (((int32_t)(p2 >> 32)) >> rps[j + 2].r_hi_shift) + out_zp;
              int64_t p3 = (int64_t)t3 * rps[j + 3].mult; p3 += rps[j + 3].half + (p3 >> 63); r3 = (((int32_t)(p3 >> 32)) >> rps[j + 3].r_hi_shift) + out_zp;
            #endif
            if (r0 < out_min) r0 = out_min; if (r0 > out_max) r0 = out_max;
            if (r1 < out_min) r1 = out_min; if (r1 > out_max) r1 = out_max;
            if (r2 < out_min) r2 = out_min; if (r2 > out_max) r2 = out_max;
            if (r3 < out_min) r3 = out_min; if (r3 > out_max) r3 = out_max;
          } else {
            r0 = pie_apply_requant_i32(t0, &rps[j + 0], out_zp, out_min, out_max);
            r1 = pie_apply_requant_i32(t1, &rps[j + 1], out_zp, out_min, out_max);
            r2 = pie_apply_requant_i32(t2, &rps[j + 2], out_zp, out_min, out_max);
            r3 = pie_apply_requant_i32(t3, &rps[j + 3], out_zp, out_min, out_max);
          }
          o32[j >> 2] = ((uint32_t)(uint8_t)(int8_t)r0) |
                        (((uint32_t)(uint8_t)(int8_t)r1) << 8) |
                        (((uint32_t)(uint8_t)(int8_t)r2) << 16) |
                        (((uint32_t)(uint8_t)(int8_t)r3) << 24);
        }
      }
      for (; j < n_cnt; j++) {
        out_ptr[j] = (int8_t)(can_i32
          ? pie_apply_requant_i32(acc[j] + (int32_t)col_const[j] + row32, &rps[j], out_zp, out_min, out_max)
          : pie_apply_requant_i64((int64_t)acc[j] + col_const[j] + row_const, &rps[j], out_zp, out_min, out_max));
      }
      break;
    }

    // case PIE_EPILOGUE_LUT: {
    //   int8_t *out_ptr = (int8_t *)out_base + out_offset;
    //   const int8_t *lut = (const int8_t *)ep->lut;
    //   const int32_t lo = (out_min < -128) ? -128 : out_min;
    //   const int32_t hi = (out_max >  127) ?  127 : out_max;
    //   if (can_i32 && ((uintptr_t)out_ptr & 3) == 0) {
    //     uint32_t *o32 = (uint32_t *)out_ptr;
    //     for (; j + 4 <= n_cnt; j += 4) {
    //       int32_t v0 = pie_apply_requant_i32(acc[j + 0] + (int32_t)col_const[j + 0] + row32, &rps[j + 0], out_zp, lo, hi);
    //       int32_t v1 = pie_apply_requant_i32(acc[j + 1] + (int32_t)col_const[j + 1] + row32, &rps[j + 1], out_zp, lo, hi);
    //       int32_t v2 = pie_apply_requant_i32(acc[j + 2] + (int32_t)col_const[j + 2] + row32, &rps[j + 2], out_zp, lo, hi);
    //       int32_t v3 = pie_apply_requant_i32(acc[j + 3] + (int32_t)col_const[j + 3] + row32, &rps[j + 3], out_zp, lo, hi);
    //       o32[j >> 2] = ((uint32_t)(uint8_t)lut[v0 + 128]) | (((uint32_t)(uint8_t)lut[v1 + 128]) << 8) |
    //                     (((uint32_t)(uint8_t)lut[v2 + 128]) << 16) | (((uint32_t)(uint8_t)lut[v3 + 128]) << 24);
    //     }
    //   }
    //   for (; j < n_cnt; j++) {
    //     int32_t v = can_i32
    //       ? pie_apply_requant_i32(acc[j] + (int32_t)col_const[j] + row32, &rps[j], out_zp, lo, hi)
    //       : pie_apply_requant_i64((int64_t)acc[j] + col_const[j] + row_const, &rps[j], out_zp, lo, hi);
    //     out_ptr[j] = lut[v + 128];
    //   }
    //   break;
    // }
case PIE_EPILOGUE_LUT: {
      int8_t *out_ptr = (int8_t *)out_base + out_offset;
      const int8_t *lut = (const int8_t *)ep->lut;
      const int32_t lo = (out_min < -128) ? -128 : out_min;
      const int32_t hi = (out_max >  127) ?  127 : out_max;
      if (can_i32 && ((uintptr_t)out_ptr & 3) == 0) {
        uint32_t *o32 = (uint32_t *)out_ptr;
        for (; j + 4 <= n_cnt; j += 4) {
          int32_t t0 = acc[j + 0] + (int32_t)col_const[j + 0] + row32;
          int32_t t1 = acc[j + 1] + (int32_t)col_const[j + 1] + row32;
          int32_t t2 = acc[j + 2] + (int32_t)col_const[j + 2] + row32;
          int32_t t3 = acc[j + 3] + (int32_t)col_const[j + 3] + row32;
          int32_t v0, v1, v2, v3;
          if (__builtin_expect((rps[j + 0].right_ge_1 & rps[j + 1].right_ge_1 &
                                rps[j + 2].right_ge_1 & rps[j + 3].right_ge_1) != 0, 1)) {
            v0 = pie_requant_i32_rge1(t0, &rps[j + 0], out_zp, lo, hi);
            v1 = pie_requant_i32_rge1(t1, &rps[j + 1], out_zp, lo, hi);
            v2 = pie_requant_i32_rge1(t2, &rps[j + 2], out_zp, lo, hi);
            v3 = pie_requant_i32_rge1(t3, &rps[j + 3], out_zp, lo, hi);
          } else {
            v0 = pie_apply_requant_i32(t0, &rps[j + 0], out_zp, lo, hi);
            v1 = pie_apply_requant_i32(t1, &rps[j + 1], out_zp, lo, hi);
            v2 = pie_apply_requant_i32(t2, &rps[j + 2], out_zp, lo, hi);
            v3 = pie_apply_requant_i32(t3, &rps[j + 3], out_zp, lo, hi);
          }
          o32[j >> 2] = ((uint32_t)(uint8_t)lut[v0 + 128]) | (((uint32_t)(uint8_t)lut[v1 + 128]) << 8) |
                        (((uint32_t)(uint8_t)lut[v2 + 128]) << 16) | (((uint32_t)(uint8_t)lut[v3 + 128]) << 24);
        }
      }
      for (; j < n_cnt; j++) {
        int32_t v = can_i32
          ? pie_apply_requant_i32(acc[j] + (int32_t)col_const[j] + row32, &rps[j], out_zp, lo, hi)
          : pie_apply_requant_i64((int64_t)acc[j] + col_const[j] + row_const, &rps[j], out_zp, lo, hi);
        out_ptr[j] = lut[v + 128];
      }
      break;
    }


    

    case PIE_EPILOGUE_FSCALE: {
      int8_t *out_ptr = (int8_t *)out_base + out_offset;
      if (can_i32 && ((uintptr_t)out_ptr & 3) == 0) {
        uint32_t *o32 = (uint32_t *)out_ptr;
        for (; j + 4 <= n_cnt; j += 4) {
          int32_t v0 = pie_fpu_round_i32(pie_i32_to_f32(acc[j + 0] + (int32_t)col_const[j + 0] + row32) * fscale_panel[j + 0]) + out_zp;
          int32_t v1 = pie_fpu_round_i32(pie_i32_to_f32(acc[j + 1] + (int32_t)col_const[j + 1] + row32) * fscale_panel[j + 1]) + out_zp;
          int32_t v2 = pie_fpu_round_i32(pie_i32_to_f32(acc[j + 2] + (int32_t)col_const[j + 2] + row32) * fscale_panel[j + 2]) + out_zp;
          int32_t v3 = pie_fpu_round_i32(pie_i32_to_f32(acc[j + 3] + (int32_t)col_const[j + 3] + row32) * fscale_panel[j + 3]) + out_zp;
          if (v0 < out_min) v0 = out_min; if (v0 > out_max) v0 = out_max;
          if (v1 < out_min) v1 = out_min; if (v1 > out_max) v1 = out_max;
          if (v2 < out_min) v2 = out_min; if (v2 > out_max) v2 = out_max;
          if (v3 < out_min) v3 = out_min; if (v3 > out_max) v3 = out_max;
          o32[j >> 2] = ((uint32_t)(uint8_t)v0) | (((uint32_t)(uint8_t)v1) << 8) |
                        (((uint32_t)(uint8_t)v2) << 16) | (((uint32_t)(uint8_t)v3) << 24);
        }
      }
      for (; j < n_cnt; j++) {
        float fv = can_i32 ? pie_i32_to_f32(acc[j] + (int32_t)col_const[j] + row32)
                           : pie_i64_to_f32((int64_t)acc[j] + col_const[j] + row_const);
        int32_t v = pie_fpu_round_i32(fv * fscale_panel[j]) + out_zp;
        if (v < out_min) v = out_min; if (v > out_max) v = out_max;
        out_ptr[j] = (int8_t)v;
      }
      break;
    }
    case PIE_EPILOGUE_FLUT: {
      int8_t *out_ptr = (int8_t *)out_base + out_offset;
      const int8_t *lut = (const int8_t *)ep->lut;
      const int32_t lo = (out_min < -128) ? -128 : out_min;
      const int32_t hi = (out_max >  127) ?  127 : out_max;
      if (can_i32 && ((uintptr_t)out_ptr & 3) == 0) {
        uint32_t *o32 = (uint32_t *)out_ptr;
        for (; j + 4 <= n_cnt; j += 4) {
          int32_t v0 = pie_fpu_round_i32(pie_i32_to_f32(acc[j + 0] + (int32_t)col_const[j + 0] + row32) * fscale_panel[j + 0]) + out_zp;
          int32_t v1 = pie_fpu_round_i32(pie_i32_to_f32(acc[j + 1] + (int32_t)col_const[j + 1] + row32) * fscale_panel[j + 1]) + out_zp;
          int32_t v2 = pie_fpu_round_i32(pie_i32_to_f32(acc[j + 2] + (int32_t)col_const[j + 2] + row32) * fscale_panel[j + 2]) + out_zp;
          int32_t v3 = pie_fpu_round_i32(pie_i32_to_f32(acc[j + 3] + (int32_t)col_const[j + 3] + row32) * fscale_panel[j + 3]) + out_zp;
          if (v0 < lo) v0 = lo; if (v0 > hi) v0 = hi;
          if (v1 < lo) v1 = lo; if (v1 > hi) v1 = hi;
          if (v2 < lo) v2 = lo; if (v2 > hi) v2 = hi;
          if (v3 < lo) v3 = lo; if (v3 > hi) v3 = hi;
          o32[j >> 2] = ((uint32_t)(uint8_t)lut[v0 + 128]) | (((uint32_t)(uint8_t)lut[v1 + 128]) << 8) |
                        (((uint32_t)(uint8_t)lut[v2 + 128]) << 16) | (((uint32_t)(uint8_t)lut[v3 + 128]) << 24);
        }
      }
      for (; j < n_cnt; j++) {
        float fv = can_i32 ? pie_i32_to_f32(acc[j] + (int32_t)col_const[j] + row32)
                           : pie_i64_to_f32((int64_t)acc[j] + col_const[j] + row_const);
        int32_t v = pie_fpu_round_i32(fv * fscale_panel[j]) + out_zp;
        if (v < lo) v = lo; if (v > hi) v = hi;
        out_ptr[j] = lut[v + 128];
      }
      break;
    }

case PIE_EPILOGUE_F32: {
      float *out_ptr = (float *)out_base + out_offset;
      const float *fb = ep->fbias;
      if (fb) {
        if (can_i32) {
          for (; j + 4 <= n_cnt; j += 4) {
            float f0 = pie_i32_to_f32((int32_t)acc[j + 0] + (int32_t)col_const[j + 0] + row32);
            float f1 = pie_i32_to_f32((int32_t)acc[j + 1] + (int32_t)col_const[j + 1] + row32);
            float f2 = pie_i32_to_f32((int32_t)acc[j + 2] + (int32_t)col_const[j + 2] + row32);
            float f3 = pie_i32_to_f32((int32_t)acc[j + 3] + (int32_t)col_const[j + 3] + row32);
            out_ptr[j + 0] = fmaf(f0, fscale_panel[j + 0], fb[j + 0]);
            out_ptr[j + 1] = fmaf(f1, fscale_panel[j + 1], fb[j + 1]);
            out_ptr[j + 2] = fmaf(f2, fscale_panel[j + 2], fb[j + 2]);
            out_ptr[j + 3] = fmaf(f3, fscale_panel[j + 3], fb[j + 3]);
          }
          for (; j < n_cnt; j++) {
            out_ptr[j] = fmaf(pie_i32_to_f32((int32_t)acc[j] + (int32_t)col_const[j] + row32), fscale_panel[j], fb[j]);
          }
        } else {
          for (; j < n_cnt; j++) {
            out_ptr[j] = fmaf(pie_i64_to_f32((int64_t)acc[j] + col_const[j] + row_const), fscale_panel[j], fb[j]);
          }
        }
      } else {
        if (can_i32) {
          for (; j + 4 <= n_cnt; j += 4) {
            float f0 = pie_i32_to_f32((int32_t)acc[j + 0] + (int32_t)col_const[j + 0] + row32);
            float f1 = pie_i32_to_f32((int32_t)acc[j + 1] + (int32_t)col_const[j + 1] + row32);
            float f2 = pie_i32_to_f32((int32_t)acc[j + 2] + (int32_t)col_const[j + 2] + row32);
            float f3 = pie_i32_to_f32((int32_t)acc[j + 3] + (int32_t)col_const[j + 3] + row32);
            out_ptr[j + 0] = f0 * fscale_panel[j + 0];
            out_ptr[j + 1] = f1 * fscale_panel[j + 1];
            out_ptr[j + 2] = f2 * fscale_panel[j + 2];
            out_ptr[j + 3] = f3 * fscale_panel[j + 3];
          }
          for (; j < n_cnt; j++) {
            out_ptr[j] = pie_i32_to_f32((int32_t)acc[j] + (int32_t)col_const[j] + row32) * fscale_panel[j];
          }
        } else {
          for (; j < n_cnt; j++) {
            out_ptr[j] = pie_i64_to_f32((int64_t)acc[j] + col_const[j] + row_const) * fscale_panel[j];
          }
        }
      }
      break;
    }

case PIE_EPILOGUE_DQ: {
      float *out_ptr = (float *)out_base + out_offset;
      const float ys = ep->y_scale;
      if (can_i32) {
        for (; j + 4 <= n_cnt; j += 4) {
          int32_t t0 = acc[j + 0] + (int32_t)col_const[j + 0] + row32;
          int32_t t1 = acc[j + 1] + (int32_t)col_const[j + 1] + row32;
          int32_t t2 = acc[j + 2] + (int32_t)col_const[j + 2] + row32;
          int32_t t3 = acc[j + 3] + (int32_t)col_const[j + 3] + row32;
          int32_t q0, q1, q2, q3;
          if (__builtin_expect((rps[j + 0].right_ge_1 & rps[j + 1].right_ge_1 &
                                rps[j + 2].right_ge_1 & rps[j + 3].right_ge_1) != 0, 1)) {
            q0 = pie_requant_i32_rge1(t0, &rps[j + 0], out_zp, out_min, out_max);
            q1 = pie_requant_i32_rge1(t1, &rps[j + 1], out_zp, out_min, out_max);
            q2 = pie_requant_i32_rge1(t2, &rps[j + 2], out_zp, out_min, out_max);
            q3 = pie_requant_i32_rge1(t3, &rps[j + 3], out_zp, out_min, out_max);
          } else {
            q0 = pie_apply_requant_i32(t0, &rps[j + 0], out_zp, out_min, out_max);
            q1 = pie_apply_requant_i32(t1, &rps[j + 1], out_zp, out_min, out_max);
            q2 = pie_apply_requant_i32(t2, &rps[j + 2], out_zp, out_min, out_max);
            q3 = pie_apply_requant_i32(t3, &rps[j + 3], out_zp, out_min, out_max);
          }
          out_ptr[j + 0] = ys * (float)(q0 - out_zp);
          out_ptr[j + 1] = ys * (float)(q1 - out_zp);
          out_ptr[j + 2] = ys * (float)(q2 - out_zp);
          out_ptr[j + 3] = ys * (float)(q3 - out_zp);
        }
        for (; j < n_cnt; j++) {
          int32_t q = pie_apply_requant_i32(acc[j] + (int32_t)col_const[j] + row32, &rps[j], out_zp, out_min, out_max);
          out_ptr[j] = ys * (float)(q - out_zp);
        }
      } else {
        for (; j < n_cnt; j++) {
          int32_t q = pie_apply_requant_i64((int64_t)acc[j] + col_const[j] + row_const, &rps[j], out_zp, out_min, out_max);
          out_ptr[j] = ys * (float)(q - out_zp);
        }
      }
      break;
    }

    case PIE_EPILOGUE_FSCALE_DQ: {
      float *out_ptr = (float *)out_base + out_offset;
      const float ys = ep->y_scale;
      if (can_i32) {
        for (; j + 4 <= n_cnt; j += 4) {
          int32_t q0 = pie_fpu_round_i32(pie_i32_to_f32(acc[j + 0] + (int32_t)col_const[j + 0] + row32) * fscale_panel[j + 0]) + out_zp;
          int32_t q1 = pie_fpu_round_i32(pie_i32_to_f32(acc[j + 1] + (int32_t)col_const[j + 1] + row32) * fscale_panel[j + 1]) + out_zp;
          int32_t q2 = pie_fpu_round_i32(pie_i32_to_f32(acc[j + 2] + (int32_t)col_const[j + 2] + row32) * fscale_panel[j + 2]) + out_zp;
          int32_t q3 = pie_fpu_round_i32(pie_i32_to_f32(acc[j + 3] + (int32_t)col_const[j + 3] + row32) * fscale_panel[j + 3]) + out_zp;
          if (q0 < out_min) q0 = out_min; if (q0 > out_max) q0 = out_max;
          if (q1 < out_min) q1 = out_min; if (q1 > out_max) q1 = out_max;
          if (q2 < out_min) q2 = out_min; if (q2 > out_max) q2 = out_max;
          if (q3 < out_min) q3 = out_min; if (q3 > out_max) q3 = out_max;
          out_ptr[j + 0] = ys * (float)(q0 - out_zp);
          out_ptr[j + 1] = ys * (float)(q1 - out_zp);
          out_ptr[j + 2] = ys * (float)(q2 - out_zp);
          out_ptr[j + 3] = ys * (float)(q3 - out_zp);
        }
        for (; j < n_cnt; j++) {
          int32_t q = pie_fpu_round_i32(pie_i32_to_f32(acc[j] + (int32_t)col_const[j] + row32) * fscale_panel[j]) + out_zp;
          if (q < out_min) q = out_min; if (q > out_max) q = out_max;
          out_ptr[j] = ys * (float)(q - out_zp);
        }
      } else {
        for (; j < n_cnt; j++) {
          int32_t q = pie_fpu_round_i32(pie_i64_to_f32((int64_t)acc[j] + col_const[j] + row_const) * fscale_panel[j]) + out_zp;
          if (q < out_min) q = out_min; if (q > out_max) q = out_max;
          out_ptr[j] = ys * (float)(q - out_zp);
        }
      }
      break;
    }


  }
}

__attribute__((noinline)) void pie_epilogue_row_u8_u32(
    const uint32_t *acc, const int64_t *col_const,
    const PieRequantParams *rps, const float *fscale_panel,
    int64_t row_const, int n_cnt, const PieEpilogue *ep,
    void *out_base, size_t out_offset) {
  const int32_t out_zp  = ep->out_zp;
  const int32_t out_min = ep->out_min;
  const int32_t out_max = ep->out_max;
  const bool can_i32 = pie_row_fits_i32(row_const, col_const, n_cnt);
  const int32_t row32 = (int32_t)row_const;
  int j = 0;

  switch (ep->mode) {
    
    // case PIE_EPILOGUE_INT: {
    //   uint8_t *out_ptr = (uint8_t *)out_base + out_offset;
    //   if (can_i32 && ((uintptr_t)out_ptr & 3) == 0) {
    //     uint32_t *o32 = (uint32_t *)out_ptr;
    //     for (; j + 4 <= n_cnt; j += 4) {
    //       uint32_t b0 = (uint8_t)pie_apply_requant_i32((int32_t)acc[j + 0] + (int32_t)col_const[j + 0] + row32, &rps[j + 0], out_zp, out_min, out_max);
    //       uint32_t b1 = (uint8_t)pie_apply_requant_i32((int32_t)acc[j + 1] + (int32_t)col_const[j + 1] + row32, &rps[j + 1], out_zp, out_min, out_max);
    //       uint32_t b2 = (uint8_t)pie_apply_requant_i32((int32_t)acc[j + 2] + (int32_t)col_const[j + 2] + row32, &rps[j + 2], out_zp, out_min, out_max);
    //       uint32_t b3 = (uint8_t)pie_apply_requant_i32((int32_t)acc[j + 3] + (int32_t)col_const[j + 3] + row32, &rps[j + 3], out_zp, out_min, out_max);
    //       o32[j >> 2] = b0 | (b1 << 8) | (b2 << 16) | (b3 << 24);
    //     }
    //   }
    //   for (; j < n_cnt; j++) {
    //     out_ptr[j] = (uint8_t)(can_i32
    //       ? pie_apply_requant_i32((int32_t)acc[j] + (int32_t)col_const[j] + row32, &rps[j], out_zp, out_min, out_max)
    //       : pie_apply_requant_i64((int64_t)acc[j] + col_const[j] + row_const, &rps[j], out_zp, out_min, out_max));
    //   }
    //   break;
    // }

case PIE_EPILOGUE_INT: {
      uint8_t *out_ptr = (uint8_t *)out_base + out_offset;
      if (can_i32 && ((uintptr_t)out_ptr & 3) == 0) {
        uint32_t *o32 = (uint32_t *)out_ptr;
        for (; j + 4 <= n_cnt; j += 4) {
          int32_t t0 = (int32_t)acc[j + 0] + (int32_t)col_const[j + 0] + row32;
          int32_t t1 = (int32_t)acc[j + 1] + (int32_t)col_const[j + 1] + row32;
          int32_t t2 = (int32_t)acc[j + 2] + (int32_t)col_const[j + 2] + row32;
          int32_t t3 = (int32_t)acc[j + 3] + (int32_t)col_const[j + 3] + row32;
          int32_t r0, r1, r2, r3;
          if (__builtin_expect((rps[j + 0].right_ge_1 & rps[j + 1].right_ge_1 &
                                rps[j + 2].right_ge_1 & rps[j + 3].right_ge_1) != 0, 1)) {
            #ifdef REQUANT_SIMPLE_MUL_SHIFT
              int64_t p0 = (int64_t)t0 * rps[j + 0].mult; p0 += rps[j + 0].half + (p0 >> 63); r0 = (int32_t)(p0 >> rps[j + 0].r_hi_shift) + out_zp;
              int64_t p1 = (int64_t)t1 * rps[j + 1].mult; p1 += rps[j + 1].half + (p1 >> 63); r1 = (int32_t)(p1 >> rps[j + 1].r_hi_shift) + out_zp;
              int64_t p2 = (int64_t)t2 * rps[j + 2].mult; p2 += rps[j + 2].half + (p2 >> 63); r2 = (int32_t)(p2 >> rps[j + 2].r_hi_shift) + out_zp;
              int64_t p3 = (int64_t)t3 * rps[j + 3].mult; p3 += rps[j + 3].half + (p3 >> 63); r3 = (int32_t)(p3 >> rps[j + 3].r_hi_shift) + out_zp;
            #else
              int64_t p0 = (int64_t)t0 * rps[j + 0].mult; p0 += rps[j + 0].half + (p0 >> 63); r0 = (((int32_t)(p0 >> 32)) >> rps[j + 0].r_hi_shift) + out_zp;
              int64_t p1 = (int64_t)t1 * rps[j + 1].mult; p1 += rps[j + 1].half + (p1 >> 63); r1 = (((int32_t)(p1 >> 32)) >> rps[j + 1].r_hi_shift) + out_zp;
              int64_t p2 = (int64_t)t2 * rps[j + 2].mult; p2 += rps[j + 2].half + (p2 >> 63); r2 = (((int32_t)(p2 >> 32)) >> rps[j + 2].r_hi_shift) + out_zp;
              int64_t p3 = (int64_t)t3 * rps[j + 3].mult; p3 += rps[j + 3].half + (p3 >> 63); r3 = (((int32_t)(p3 >> 32)) >> rps[j + 3].r_hi_shift) + out_zp;
            #endif
            if (r0 < out_min) r0 = out_min; if (r0 > out_max) r0 = out_max;
            if (r1 < out_min) r1 = out_min; if (r1 > out_max) r1 = out_max;
            if (r2 < out_min) r2 = out_min; if (r2 > out_max) r2 = out_max;
            if (r3 < out_min) r3 = out_min; if (r3 > out_max) r3 = out_max;
          } else {
            r0 = pie_apply_requant_i32(t0, &rps[j + 0], out_zp, out_min, out_max);
            r1 = pie_apply_requant_i32(t1, &rps[j + 1], out_zp, out_min, out_max);
            r2 = pie_apply_requant_i32(t2, &rps[j + 2], out_zp, out_min, out_max);
            r3 = pie_apply_requant_i32(t3, &rps[j + 3], out_zp, out_min, out_max);
          }
          o32[j >> 2] = ((uint32_t)(uint8_t)r0) |
                        (((uint32_t)(uint8_t)r1) << 8) |
                        (((uint32_t)(uint8_t)r2) << 16) |
                        (((uint32_t)(uint8_t)r3) << 24);
        }
      }
      for (; j < n_cnt; j++) {
        out_ptr[j] = (uint8_t)(can_i32
          ? pie_apply_requant_i32((int32_t)acc[j] + (int32_t)col_const[j] + row32, &rps[j], out_zp, out_min, out_max)
          : pie_apply_requant_i64((int64_t)acc[j] + col_const[j] + row_const, &rps[j], out_zp, out_min, out_max));
      }
      break;
    }

case PIE_EPILOGUE_LUT: {
      uint8_t *out_ptr = (uint8_t *)out_base + out_offset;
      const uint8_t *lut = (const uint8_t *)ep->lut;
      const int32_t lo = (out_min < 0) ? 0 : out_min;
      const int32_t hi = (out_max > 255) ? 255 : out_max;
      if (can_i32 && ((uintptr_t)out_ptr & 3) == 0) {
        uint32_t *o32 = (uint32_t *)out_ptr;
        for (; j + 4 <= n_cnt; j += 4) {
          int32_t t0 = (int32_t)acc[j + 0] + (int32_t)col_const[j + 0] + row32;
          int32_t t1 = (int32_t)acc[j + 1] + (int32_t)col_const[j + 1] + row32;
          int32_t t2 = (int32_t)acc[j + 2] + (int32_t)col_const[j + 2] + row32;
          int32_t t3 = (int32_t)acc[j + 3] + (int32_t)col_const[j + 3] + row32;
          int32_t v0, v1, v2, v3;
          if (__builtin_expect((rps[j + 0].right_ge_1 & rps[j + 1].right_ge_1 &
                                rps[j + 2].right_ge_1 & rps[j + 3].right_ge_1) != 0, 1)) {
            v0 = pie_requant_i32_rge1(t0, &rps[j + 0], out_zp, lo, hi);
            v1 = pie_requant_i32_rge1(t1, &rps[j + 1], out_zp, lo, hi);
            v2 = pie_requant_i32_rge1(t2, &rps[j + 2], out_zp, lo, hi);
            v3 = pie_requant_i32_rge1(t3, &rps[j + 3], out_zp, lo, hi);
          } else {
            v0 = pie_apply_requant_i32(t0, &rps[j + 0], out_zp, lo, hi);
            v1 = pie_apply_requant_i32(t1, &rps[j + 1], out_zp, lo, hi);
            v2 = pie_apply_requant_i32(t2, &rps[j + 2], out_zp, lo, hi);
            v3 = pie_apply_requant_i32(t3, &rps[j + 3], out_zp, lo, hi);
          }
          o32[j >> 2] = ((uint32_t)lut[v0]) | (((uint32_t)lut[v1]) << 8) |
                        (((uint32_t)lut[v2]) << 16) | (((uint32_t)lut[v3]) << 24);
        }
      }
      for (; j < n_cnt; j++) {
        int32_t v = can_i32
          ? pie_apply_requant_i32((int32_t)acc[j] + (int32_t)col_const[j] + row32, &rps[j], out_zp, lo, hi)
          : pie_apply_requant_i64((int64_t)acc[j] + col_const[j] + row_const, &rps[j], out_zp, lo, hi);
        out_ptr[j] = lut[v];
      }
      break;
    }

    
    case PIE_EPILOGUE_FSCALE: {
      uint8_t *out_ptr = (uint8_t *)out_base + out_offset;
      if (can_i32 && ((uintptr_t)out_ptr & 3) == 0) {
        uint32_t *o32 = (uint32_t *)out_ptr;
        for (; j + 4 <= n_cnt; j += 4) {
          int32_t v0 = pie_fpu_round_i32(pie_i32_to_f32((int32_t)acc[j + 0] + (int32_t)col_const[j + 0] + row32) * fscale_panel[j + 0]) + out_zp;
          int32_t v1 = pie_fpu_round_i32(pie_i32_to_f32((int32_t)acc[j + 1] + (int32_t)col_const[j + 1] + row32) * fscale_panel[j + 1]) + out_zp;
          int32_t v2 = pie_fpu_round_i32(pie_i32_to_f32((int32_t)acc[j + 2] + (int32_t)col_const[j + 2] + row32) * fscale_panel[j + 2]) + out_zp;
          int32_t v3 = pie_fpu_round_i32(pie_i32_to_f32((int32_t)acc[j + 3] + (int32_t)col_const[j + 3] + row32) * fscale_panel[j + 3]) + out_zp;
          if (v0 < out_min) v0 = out_min; if (v0 > out_max) v0 = out_max;
          if (v1 < out_min) v1 = out_min; if (v1 > out_max) v1 = out_max;
          if (v2 < out_min) v2 = out_min; if (v2 > out_max) v2 = out_max;
          if (v3 < out_min) v3 = out_min; if (v3 > out_max) v3 = out_max;
          o32[j >> 2] = ((uint32_t)(uint8_t)v0) | (((uint32_t)(uint8_t)v1) << 8) |
                        (((uint32_t)(uint8_t)v2) << 16) | (((uint32_t)(uint8_t)v3) << 24);
        }
      }
      for (; j < n_cnt; j++) {
        float fv = can_i32 ? pie_i32_to_f32((int32_t)acc[j] + (int32_t)col_const[j] + row32)
                           : pie_i64_to_f32((int64_t)acc[j] + col_const[j] + row_const);
        int32_t v = pie_fpu_round_i32(fv * fscale_panel[j]) + out_zp;
        if (v < out_min) v = out_min; if (v > out_max) v = out_max;
        out_ptr[j] = (uint8_t)v;
      }
      break;
    }
    case PIE_EPILOGUE_FLUT: {
      uint8_t *out_ptr = (uint8_t *)out_base + out_offset;
      const uint8_t *lut = (const uint8_t *)ep->lut;
      const int32_t lo = (out_min < 0) ? 0 : out_min;
      const int32_t hi = (out_max > 255) ? 255 : out_max;
      if (can_i32 && ((uintptr_t)out_ptr & 3) == 0) {
        uint32_t *o32 = (uint32_t *)out_ptr;
        for (; j + 4 <= n_cnt; j += 4) {
          int32_t v0 = pie_fpu_round_i32(pie_i32_to_f32((int32_t)acc[j + 0] + (int32_t)col_const[j + 0] + row32) * fscale_panel[j + 0]) + out_zp;
          int32_t v1 = pie_fpu_round_i32(pie_i32_to_f32((int32_t)acc[j + 1] + (int32_t)col_const[j + 1] + row32) * fscale_panel[j + 1]) + out_zp;
          int32_t v2 = pie_fpu_round_i32(pie_i32_to_f32((int32_t)acc[j + 2] + (int32_t)col_const[j + 2] + row32) * fscale_panel[j + 2]) + out_zp;
          int32_t v3 = pie_fpu_round_i32(pie_i32_to_f32((int32_t)acc[j + 3] + (int32_t)col_const[j + 3] + row32) * fscale_panel[j + 3]) + out_zp;
          if (v0 < lo) v0 = lo; if (v0 > hi) v0 = hi;
          if (v1 < lo) v1 = lo; if (v1 > hi) v1 = hi;
          if (v2 < lo) v2 = lo; if (v2 > hi) v2 = hi;
          if (v3 < lo) v3 = lo; if (v3 > hi) v3 = hi;
          o32[j >> 2] = ((uint32_t)lut[v0]) | (((uint32_t)lut[v1]) << 8) |
                        (((uint32_t)lut[v2]) << 16) | (((uint32_t)lut[v3]) << 24);
        }
      }
      for (; j < n_cnt; j++) {
        float fv = can_i32 ? pie_i32_to_f32((int32_t)acc[j] + (int32_t)col_const[j] + row32)
                           : pie_i64_to_f32((int64_t)acc[j] + col_const[j] + row_const);
        int32_t v = pie_fpu_round_i32(fv * fscale_panel[j]) + out_zp;
        if (v < lo) v = lo; if (v > hi) v = hi;
        out_ptr[j] = lut[v];
      }
      break;
    }



// case PIE_EPILOGUE_F32: {
//       float *out_ptr = (float *)out_base + out_offset;
//       const float *fb = ep->fbias;
//       if (fb) {
//       if (can_i32) {
//         for (; j < n_cnt; j++) {
//           out_ptr[j] = fmaf(pie_i32_to_f32((int32_t)acc[j] + (int32_t)col_const[j] + row32), fscale_panel[j], fb[j]);
//         }
//       } else {
//         for (; j < n_cnt; j++) {
//           out_ptr[j] = fmaf(pie_i64_to_f32((int64_t)acc[j] + col_const[j] + row_const), fscale_panel[j], fb[j]);
//         }
//       }
//     }  else {
//         if (can_i32) {
//           for (; j < n_cnt; j++) {
//             out_ptr[j] = pie_i32_to_f32((int32_t)acc[j] + (int32_t)col_const[j] + row32) * fscale_panel[j];
//           }
//         } else {
//           for (; j < n_cnt; j++) {
//             out_ptr[j] = pie_i64_to_f32((int64_t)acc[j] + col_const[j] + row_const) * fscale_panel[j];
//           }
//         }
//       }
//       break;
//     }

//     case PIE_EPILOGUE_DQ: {
//       float *out_ptr = (float *)out_base + out_offset;
//       const float ys = ep->y_scale;
//       if (can_i32) {
//         for (; j < n_cnt; j++) {
//           int32_t q = pie_apply_requant_i32((int32_t)acc[j] + (int32_t)col_const[j] + row32, &rps[j], out_zp, out_min, out_max);
//           out_ptr[j] = ys * (float)(q - out_zp);
//         }
//       } else {
//         for (; j < n_cnt; j++) {
//           int32_t q = pie_apply_requant_i64((int64_t)acc[j] + col_const[j] + row_const, &rps[j], out_zp, out_min, out_max);
//           out_ptr[j] = ys * (float)(q - out_zp);
//         }
//       }
//       break;
//     }
//     case PIE_EPILOGUE_FSCALE_DQ: {
//       float *out_ptr = (float *)out_base + out_offset;
//       const float ys = ep->y_scale;
//       if (can_i32) {
//         for (; j < n_cnt; j++) {
//           int32_t q = pie_fpu_round_i32(pie_i32_to_f32((int32_t)acc[j] + (int32_t)col_const[j] + row32) * fscale_panel[j]) + out_zp;
//           if (q < out_min) q = out_min; if (q > out_max) q = out_max;
//           out_ptr[j] = ys * (float)(q - out_zp);
//         }
//       } else {
//         for (; j < n_cnt; j++) {
//           int32_t q = pie_fpu_round_i32(pie_i64_to_f32((int64_t)acc[j] + col_const[j] + row_const) * fscale_panel[j]) + out_zp;
//           if (q < out_min) q = out_min; if (q > out_max) q = out_max;
//           out_ptr[j] = ys * (float)(q - out_zp);
//         }
//       }
//       break;
//     }

case PIE_EPILOGUE_F32: {
      float *out_ptr = (float *)out_base + out_offset;
      const float *fb = ep->fbias;
      if (fb) {
        if (can_i32) {
          for (; j + 4 <= n_cnt; j += 4) {
            float f0 = pie_i32_to_f32((int32_t)acc[j + 0] + (int32_t)col_const[j + 0] + row32);
            float f1 = pie_i32_to_f32((int32_t)acc[j + 1] + (int32_t)col_const[j + 1] + row32);
            float f2 = pie_i32_to_f32((int32_t)acc[j + 2] + (int32_t)col_const[j + 2] + row32);
            float f3 = pie_i32_to_f32((int32_t)acc[j + 3] + (int32_t)col_const[j + 3] + row32);
            out_ptr[j + 0] = fmaf(f0, fscale_panel[j + 0], fb[j + 0]);
            out_ptr[j + 1] = fmaf(f1, fscale_panel[j + 1], fb[j + 1]);
            out_ptr[j + 2] = fmaf(f2, fscale_panel[j + 2], fb[j + 2]);
            out_ptr[j + 3] = fmaf(f3, fscale_panel[j + 3], fb[j + 3]);
          }
          for (; j < n_cnt; j++) {
            out_ptr[j] = fmaf(pie_i32_to_f32((int32_t)acc[j] + (int32_t)col_const[j] + row32), fscale_panel[j], fb[j]);
          }
        } else {
          for (; j < n_cnt; j++) {
            out_ptr[j] = fmaf(pie_i64_to_f32((int64_t)acc[j] + col_const[j] + row_const), fscale_panel[j], fb[j]);
          }
        }
      } else {
        if (can_i32) {
          for (; j + 4 <= n_cnt; j += 4) {
            float f0 = pie_i32_to_f32((int32_t)acc[j + 0] + (int32_t)col_const[j + 0] + row32);
            float f1 = pie_i32_to_f32((int32_t)acc[j + 1] + (int32_t)col_const[j + 1] + row32);
            float f2 = pie_i32_to_f32((int32_t)acc[j + 2] + (int32_t)col_const[j + 2] + row32);
            float f3 = pie_i32_to_f32((int32_t)acc[j + 3] + (int32_t)col_const[j + 3] + row32);
            out_ptr[j + 0] = f0 * fscale_panel[j + 0];
            out_ptr[j + 1] = f1 * fscale_panel[j + 1];
            out_ptr[j + 2] = f2 * fscale_panel[j + 2];
            out_ptr[j + 3] = f3 * fscale_panel[j + 3];
          }
          for (; j < n_cnt; j++) {
            out_ptr[j] = pie_i32_to_f32((int32_t)acc[j] + (int32_t)col_const[j] + row32) * fscale_panel[j];
          }
        } else {
          for (; j < n_cnt; j++) {
            out_ptr[j] = pie_i64_to_f32((int64_t)acc[j] + col_const[j] + row_const) * fscale_panel[j];
          }
        }
      }
      break;
    }


    case PIE_EPILOGUE_DQ: {
      float *out_ptr = (float *)out_base + out_offset;
      const float ys = ep->y_scale;
      if (can_i32) {
        for (; j + 4 <= n_cnt; j += 4) {
          int32_t t0 = (int32_t)acc[j + 0] + (int32_t)col_const[j + 0] + row32;
          int32_t t1 = (int32_t)acc[j + 1] + (int32_t)col_const[j + 1] + row32;
          int32_t t2 = (int32_t)acc[j + 2] + (int32_t)col_const[j + 2] + row32;
          int32_t t3 = (int32_t)acc[j + 3] + (int32_t)col_const[j + 3] + row32;
          int32_t q0, q1, q2, q3;
          if (__builtin_expect((rps[j + 0].right_ge_1 & rps[j + 1].right_ge_1 &
                                rps[j + 2].right_ge_1 & rps[j + 3].right_ge_1) != 0, 1)) {
            q0 = pie_requant_i32_rge1(t0, &rps[j + 0], out_zp, out_min, out_max);
            q1 = pie_requant_i32_rge1(t1, &rps[j + 1], out_zp, out_min, out_max);
            q2 = pie_requant_i32_rge1(t2, &rps[j + 2], out_zp, out_min, out_max);
            q3 = pie_requant_i32_rge1(t3, &rps[j + 3], out_zp, out_min, out_max);
          } else {
            q0 = pie_apply_requant_i32(t0, &rps[j + 0], out_zp, out_min, out_max);
            q1 = pie_apply_requant_i32(t1, &rps[j + 1], out_zp, out_min, out_max);
            q2 = pie_apply_requant_i32(t2, &rps[j + 2], out_zp, out_min, out_max);
            q3 = pie_apply_requant_i32(t3, &rps[j + 3], out_zp, out_min, out_max);
          }
          out_ptr[j + 0] = ys * (float)(q0 - out_zp);
          out_ptr[j + 1] = ys * (float)(q1 - out_zp);
          out_ptr[j + 2] = ys * (float)(q2 - out_zp);
          out_ptr[j + 3] = ys * (float)(q3 - out_zp);
        }
        for (; j < n_cnt; j++) {
          int32_t q = pie_apply_requant_i32((int32_t)acc[j] + (int32_t)col_const[j] + row32, &rps[j], out_zp, out_min, out_max);
          out_ptr[j] = ys * (float)(q - out_zp);
        }
      } else {
        for (; j < n_cnt; j++) {
          int32_t q = pie_apply_requant_i64((int64_t)acc[j] + col_const[j] + row_const, &rps[j], out_zp, out_min, out_max);
          out_ptr[j] = ys * (float)(q - out_zp);
        }
      }
      break;
    }


    case PIE_EPILOGUE_FSCALE_DQ: {
      float *out_ptr = (float *)out_base + out_offset;
      const float ys = ep->y_scale;
      if (can_i32) {
        for (; j + 4 <= n_cnt; j += 4) {
          int32_t q0 = pie_fpu_round_i32(pie_i32_to_f32((int32_t)acc[j + 0] + (int32_t)col_const[j + 0] + row32) * fscale_panel[j + 0]) + out_zp;
          int32_t q1 = pie_fpu_round_i32(pie_i32_to_f32((int32_t)acc[j + 1] + (int32_t)col_const[j + 1] + row32) * fscale_panel[j + 1]) + out_zp;
          int32_t q2 = pie_fpu_round_i32(pie_i32_to_f32((int32_t)acc[j + 2] + (int32_t)col_const[j + 2] + row32) * fscale_panel[j + 2]) + out_zp;
          int32_t q3 = pie_fpu_round_i32(pie_i32_to_f32((int32_t)acc[j + 3] + (int32_t)col_const[j + 3] + row32) * fscale_panel[j + 3]) + out_zp;
          if (q0 < out_min) q0 = out_min; if (q0 > out_max) q0 = out_max;
          if (q1 < out_min) q1 = out_min; if (q1 > out_max) q1 = out_max;
          if (q2 < out_min) q2 = out_min; if (q2 > out_max) q2 = out_max;
          if (q3 < out_min) q3 = out_min; if (q3 > out_max) q3 = out_max;
          out_ptr[j + 0] = ys * (float)(q0 - out_zp);
          out_ptr[j + 1] = ys * (float)(q1 - out_zp);
          out_ptr[j + 2] = ys * (float)(q2 - out_zp);
          out_ptr[j + 3] = ys * (float)(q3 - out_zp);
        }
        for (; j < n_cnt; j++) {
          int32_t q = pie_fpu_round_i32(pie_i32_to_f32((int32_t)acc[j] + (int32_t)col_const[j] + row32) * fscale_panel[j]) + out_zp;
          if (q < out_min) q = out_min; if (q > out_max) q = out_max;
          out_ptr[j] = ys * (float)(q - out_zp);
        }
      } else {
        for (; j < n_cnt; j++) {
          int32_t q = pie_fpu_round_i32(pie_i64_to_f32((int64_t)acc[j] + col_const[j] + row_const) * fscale_panel[j]) + out_zp;
          if (q < out_min) q = out_min; if (q > out_max) q = out_max;
          out_ptr[j] = ys * (float)(q - out_zp);
        }
      }
      break;
    }



  }
}
__attribute__((noinline)) void pie_epilogue_row_s16_i64(
    const int64_t *acc, const int64_t *col_const,
    const PieRequantParams *rps, const float *fscale_panel,
    int64_t row_const, int n_cnt, const PieEpilogue *ep,
    void *out_base, size_t out_offset) {
  const int32_t out_zp  = ep->out_zp;
  const int32_t out_min = ep->out_min;
  const int32_t out_max = ep->out_max;
  int j = 0;

  switch (ep->mode) {
    case PIE_EPILOGUE_INT: {
      int16_t *out_ptr = (int16_t *)out_base + out_offset;
      if (((uintptr_t)out_ptr & 3) == 0) {
        uint32_t *o32 = (uint32_t *)out_ptr;
        for (; j + 2 <= n_cnt; j += 2) {
          uint32_t h0 = (uint16_t)(int16_t)pie_apply_requant_i64(acc[j + 0] + col_const[j + 0] + row_const, &rps[j + 0], out_zp, out_min, out_max);
          uint32_t h1 = (uint16_t)(int16_t)pie_apply_requant_i64(acc[j + 1] + col_const[j + 1] + row_const, &rps[j + 1], out_zp, out_min, out_max);
          o32[j >> 1] = h0 | (h1 << 16);
        }
      }
      for (; j < n_cnt; j++) {
        out_ptr[j] = (int16_t)pie_apply_requant_i64(acc[j] + col_const[j] + row_const, &rps[j], out_zp, out_min, out_max);
      }
      break;
    }
    case PIE_EPILOGUE_FSCALE: {
      int16_t *out_ptr = (int16_t *)out_base + out_offset;
      for (; j < n_cnt; j++) {
        int32_t v = pie_fpu_round_i32(pie_i64_to_f32(acc[j] + col_const[j] + row_const) * fscale_panel[j]) + out_zp;
        if (v < out_min) v = out_min; if (v > out_max) v = out_max;
        out_ptr[j] = (int16_t)v;
      }
      break;
    }
    case PIE_EPILOGUE_LUT: {
      int16_t *out_ptr = (int16_t *)out_base + out_offset;
      const int16_t *lut = (const int16_t *)ep->lut;
      const int32_t lo = (out_min < -32768) ? -32768 : out_min;
      const int32_t hi = (out_max >  32767) ?  32767 : out_max;
      for (; j < n_cnt; j++) {
        int32_t v = pie_apply_requant_i64(acc[j] + col_const[j] + row_const, &rps[j], out_zp, lo, hi);
        out_ptr[j] = pie_lut_lookup_s16(v, lut);
      }
      break;
    }
    case PIE_EPILOGUE_FLUT: {
      int16_t *out_ptr = (int16_t *)out_base + out_offset;
      const int16_t *lut = (const int16_t *)ep->lut;
      const int32_t lo = (out_min < -32768) ? -32768 : out_min;
      const int32_t hi = (out_max >  32767) ?  32767 : out_max;
      for (; j < n_cnt; j++) {
        int32_t v = pie_fpu_round_i32(pie_i64_to_f32(acc[j] + col_const[j] + row_const) * fscale_panel[j]) + out_zp;
        if (v < lo) v = lo; if (v > hi) v = hi;
        out_ptr[j] = pie_lut_lookup_s16(v, lut);
      }
      break;
    }

case PIE_EPILOGUE_F32: {
      float *out_ptr = (float *)out_base + out_offset;
      const float *fb = ep->fbias;
      if (fb) {
      for (; j < n_cnt; j++) {
        out_ptr[j] = fmaf(pie_i64_to_f32(acc[j] + col_const[j] + row_const), fscale_panel[j], fb[j]);
      }
    } else {
        for (; j < n_cnt; j++) {
          out_ptr[j] = pie_i64_to_f32(acc[j] + col_const[j] + row_const) * fscale_panel[j];
        }
      }
      break;
    }

    case PIE_EPILOGUE_DQ: {
      float *out_ptr = (float *)out_base + out_offset;
      const float ys = ep->y_scale;
      for (; j < n_cnt; j++) {
        int32_t q = pie_apply_requant_i64(acc[j] + col_const[j] + row_const, &rps[j], out_zp, out_min, out_max);
        out_ptr[j] = ys * (float)(q - out_zp);
      }
      break;
    }
    case PIE_EPILOGUE_FSCALE_DQ: {
      float *out_ptr = (float *)out_base + out_offset;
      const float ys = ep->y_scale;
      for (; j < n_cnt; j++) {
        int32_t q = pie_fpu_round_i32(pie_i64_to_f32(acc[j] + col_const[j] + row_const) * fscale_panel[j]) + out_zp;
        if (q < out_min) q = out_min; if (q > out_max) q = out_max;
        out_ptr[j] = ys * (float)(q - out_zp);
      }
      break;
    }
  }
}

__attribute__((noinline)) void pie_epilogue_ncl_row_s8_i32(
    const int32_t *acc, const int64_t *col_const,
    const PieRequantParams *rp, float fscale_oc,
    int64_t row_const, int n_cnt, const PieEpilogue *ep,
    void *out_base, size_t out_offset) {
  const int32_t out_zp  = ep->out_zp;
  const int32_t out_min = ep->out_min;
  const int32_t out_max = ep->out_max;

  const bool can_i32 = pie_row_fits_i32(row_const, col_const, n_cnt);
  const int32_t row32 = (int32_t)row_const;
  int j = 0;

  switch (ep->mode) {
    case PIE_EPILOGUE_INT: {
      int8_t *out_ptr = (int8_t *)out_base + out_offset;
      const int32_t mult = rp->mult;
      const int64_t half = rp->half;
      const int r_hi_shift = rp->r_hi_shift;
      if (__builtin_expect(rp->right_ge_1, 1) && ((uintptr_t)out_ptr & 3) == 0) {
        uint32_t *o32 = (uint32_t *)out_ptr;
        for (; j + 4 <= n_cnt; j += 4) {
          int64_t t0 = (int64_t)acc[j + 0] + col_const[j + 0] + row_const;
          int64_t t1 = (int64_t)acc[j + 1] + col_const[j + 1] + row_const;
          int64_t t2 = (int64_t)acc[j + 2] + col_const[j + 2] + row_const;
          int64_t t3 = (int64_t)acc[j + 3] + col_const[j + 3] + row_const;
          int32_t r0, r1, r2, r3;
          if (__builtin_expect(((int64_t)(int32_t)t0 == t0) & ((int64_t)(int32_t)t1 == t1) &
                               ((int64_t)(int32_t)t2 == t2) & ((int64_t)(int32_t)t3 == t3), 1)) {
            #ifdef REQUANT_SIMPLE_MUL_SHIFT
              int64_t p0 = (int64_t)(int32_t)t0 * mult; p0 += half + (p0 >> 63); r0 = (int32_t)(p0 >> r_hi_shift) + out_zp;
              int64_t p1 = (int64_t)(int32_t)t1 * mult; p1 += half + (p1 >> 63); r1 = (int32_t)(p1 >> r_hi_shift) + out_zp;
              int64_t p2 = (int64_t)(int32_t)t2 * mult; p2 += half + (p2 >> 63); r2 = (int32_t)(p2 >> r_hi_shift) + out_zp;
              int64_t p3 = (int64_t)(int32_t)t3 * mult; p3 += half + (p3 >> 63); r3 = (int32_t)(p3 >> r_hi_shift) + out_zp;
            #else
              int64_t p0 = (int64_t)(int32_t)t0 * mult; p0 += half + (p0 >> 63); r0 = (((int32_t)(p0 >> 32)) >> r_hi_shift) + out_zp;
              int64_t p1 = (int64_t)(int32_t)t1 * mult; p1 += half + (p1 >> 63); r1 = (((int32_t)(p1 >> 32)) >> r_hi_shift) + out_zp;
              int64_t p2 = (int64_t)(int32_t)t2 * mult; p2 += half + (p2 >> 63); r2 = (((int32_t)(p2 >> 32)) >> r_hi_shift) + out_zp;
              int64_t p3 = (int64_t)(int32_t)t3 * mult; p3 += half + (p3 >> 63); r3 = (((int32_t)(p3 >> 32)) >> r_hi_shift) + out_zp;
            #endif
            if (r0 < out_min) r0 = out_min; if (r0 > out_max) r0 = out_max;
            if (r1 < out_min) r1 = out_min; if (r1 > out_max) r1 = out_max;
            if (r2 < out_min) r2 = out_min; if (r2 > out_max) r2 = out_max;
            if (r3 < out_min) r3 = out_min; if (r3 > out_max) r3 = out_max;
          } else {
            r0 = pie_apply_requant_i64(t0, rp, out_zp, out_min, out_max);
            r1 = pie_apply_requant_i64(t1, rp, out_zp, out_min, out_max);
            r2 = pie_apply_requant_i64(t2, rp, out_zp, out_min, out_max);
            r3 = pie_apply_requant_i64(t3, rp, out_zp, out_min, out_max);
          }
          o32[j >> 2] = ((uint32_t)(uint8_t)r0) | (((uint32_t)(uint8_t)r1) << 8) |
                        (((uint32_t)(uint8_t)r2) << 16) | (((uint32_t)(uint8_t)r3) << 24);
        }
      }
      for (; j < n_cnt; j++) {
        out_ptr[j] = (int8_t)pie_apply_requant_i64((int64_t)acc[j] + col_const[j] + row_const, rp, out_zp, out_min, out_max);
      }
      break;
    }

  case PIE_EPILOGUE_LUT: {
      int8_t *out_ptr = (int8_t *)out_base + out_offset;
      const int8_t *lut = (const int8_t *)ep->lut;
      const int32_t lo = (out_min < -128) ? -128 : out_min;
      const int32_t hi = (out_max >  127) ?  127 : out_max;
      if (can_i32 && ((uintptr_t)out_ptr & 3) == 0) {
        uint32_t *o32 = (uint32_t *)out_ptr;
        for (; j + 4 <= n_cnt; j += 4) {
          int32_t v0 = pie_apply_requant_i32(acc[j + 0] + (int32_t)col_const[j + 0] + row32, rp, out_zp, lo, hi);
          int32_t v1 = pie_apply_requant_i32(acc[j + 1] + (int32_t)col_const[j + 1] + row32, rp, out_zp, lo, hi);
          int32_t v2 = pie_apply_requant_i32(acc[j + 2] + (int32_t)col_const[j + 2] + row32, rp, out_zp, lo, hi);
          int32_t v3 = pie_apply_requant_i32(acc[j + 3] + (int32_t)col_const[j + 3] + row32, rp, out_zp, lo, hi);
          o32[j >> 2] = ((uint32_t)(uint8_t)lut[v0 + 128]) | (((uint32_t)(uint8_t)lut[v1 + 128]) << 8) |
                        (((uint32_t)(uint8_t)lut[v2 + 128]) << 16) | (((uint32_t)(uint8_t)lut[v3 + 128]) << 24);
        }
      }
      for (; j < n_cnt; j++) {
        int32_t v = can_i32
          ? pie_apply_requant_i32(acc[j] + (int32_t)col_const[j] + row32, rp, out_zp, lo, hi)
          : pie_apply_requant_i64((int64_t)acc[j] + col_const[j] + row_const, rp, out_zp, lo, hi);
        out_ptr[j] = lut[v + 128];
      }
      break;
    }

    case PIE_EPILOGUE_FLUT: {
      int8_t *out_ptr = (int8_t *)out_base + out_offset;
      const int8_t *lut = (const int8_t *)ep->lut;
      const int32_t lo = (out_min < -128) ? -128 : out_min;
      const int32_t hi = (out_max >  127) ?  127 : out_max;
      if (((uintptr_t)out_ptr & 3) == 0) {
        uint32_t *o32 = (uint32_t *)out_ptr;
        for (; j + 4 <= n_cnt; j += 4) {
          int32_t v0 = pie_fpu_round_i32(pie_i64_to_f32((int64_t)acc[j + 0] + col_const[j + 0] + row_const) * fscale_oc) + out_zp;
          int32_t v1 = pie_fpu_round_i32(pie_i64_to_f32((int64_t)acc[j + 1] + col_const[j + 1] + row_const) * fscale_oc) + out_zp;
          int32_t v2 = pie_fpu_round_i32(pie_i64_to_f32((int64_t)acc[j + 2] + col_const[j + 2] + row_const) * fscale_oc) + out_zp;
          int32_t v3 = pie_fpu_round_i32(pie_i64_to_f32((int64_t)acc[j + 3] + col_const[j + 3] + row_const) * fscale_oc) + out_zp;
          if (v0 < lo) v0 = lo; if (v0 > hi) v0 = hi;
          if (v1 < lo) v1 = lo; if (v1 > hi) v1 = hi;
          if (v2 < lo) v2 = lo; if (v2 > hi) v2 = hi;
          if (v3 < lo) v3 = lo; if (v3 > hi) v3 = hi;
          o32[j >> 2] = ((uint32_t)(uint8_t)lut[v0 + 128]) | (((uint32_t)(uint8_t)lut[v1 + 128]) << 8) |
                        (((uint32_t)(uint8_t)lut[v2 + 128]) << 16) | (((uint32_t)(uint8_t)lut[v3 + 128]) << 24);
        }
      }
      for (; j < n_cnt; j++) {
        int32_t v = pie_fpu_round_i32(pie_i64_to_f32((int64_t)acc[j] + col_const[j] + row_const) * fscale_oc) + out_zp;
        if (v < lo) v = lo; if (v > hi) v = hi;
        out_ptr[j] = lut[v + 128];
      }
      break;
    }
    case PIE_EPILOGUE_FSCALE: {
      int8_t *out_ptr = (int8_t *)out_base + out_offset;
      if (((uintptr_t)out_ptr & 3) == 0) {
        uint32_t *o32 = (uint32_t *)out_ptr;
        for (; j + 4 <= n_cnt; j += 4) {
          int32_t v0 = pie_fpu_round_i32(pie_i64_to_f32((int64_t)acc[j + 0] + col_const[j + 0] + row_const) * fscale_oc) + out_zp;
          int32_t v1 = pie_fpu_round_i32(pie_i64_to_f32((int64_t)acc[j + 1] + col_const[j + 1] + row_const) * fscale_oc) + out_zp;
          int32_t v2 = pie_fpu_round_i32(pie_i64_to_f32((int64_t)acc[j + 2] + col_const[j + 2] + row_const) * fscale_oc) + out_zp;
          int32_t v3 = pie_fpu_round_i32(pie_i64_to_f32((int64_t)acc[j + 3] + col_const[j + 3] + row_const) * fscale_oc) + out_zp;
          if (v0 < out_min) v0 = out_min; if (v0 > out_max) v0 = out_max;
          if (v1 < out_min) v1 = out_min; if (v1 > out_max) v1 = out_max;
          if (v2 < out_min) v2 = out_min; if (v2 > out_max) v2 = out_max;
          if (v3 < out_min) v3 = out_min; if (v3 > out_max) v3 = out_max;
          o32[j >> 2] = ((uint32_t)(uint8_t)v0) | (((uint32_t)(uint8_t)v1) << 8) |
                        (((uint32_t)(uint8_t)v2) << 16) | (((uint32_t)(uint8_t)v3) << 24);
        }
      }
      for (; j < n_cnt; j++) {
        int32_t v = pie_fpu_round_i32(pie_i64_to_f32((int64_t)acc[j] + col_const[j] + row_const) * fscale_oc) + out_zp;
        if (v < out_min) v = out_min; if (v > out_max) v = out_max;
        out_ptr[j] = (int8_t)v;
      }
      break;
    }

    case PIE_EPILOGUE_F32: {
      float *out_ptr = (float *)out_base + out_offset;
      if (ep->fbias) {
      const float fb_oc = ep->fbias[0];
      for (; j < n_cnt; j++) {
        out_ptr[j] = fmaf(pie_i64_to_f32((int64_t)acc[j] + col_const[j] + row_const), fscale_oc, fb_oc);
      }
    } else {
        for (; j < n_cnt; j++) {
          out_ptr[j] = pie_i64_to_f32((int64_t)acc[j] + col_const[j] + row_const) * fscale_oc;
        }
      }
      break;
    }

    case PIE_EPILOGUE_DQ: {
      float *out_ptr = (float *)out_base + out_offset;
      const float ys = ep->y_scale;
      if (can_i32) {
        for (; j < n_cnt; j++) {
          int32_t q = pie_apply_requant_i32(acc[j] + (int32_t)col_const[j] + row32, rp, out_zp, out_min, out_max);
          out_ptr[j] = ys * (float)(q - out_zp);
        }
      } else {
        for (; j < n_cnt; j++) {
          int32_t q = pie_apply_requant_i64((int64_t)acc[j] + col_const[j] + row_const, rp, out_zp, out_min, out_max);
          out_ptr[j] = ys * (float)(q - out_zp);
        }
      }
      break;
    }


    case PIE_EPILOGUE_FSCALE_DQ: {
      float *out_ptr = (float *)out_base + out_offset;
      const float ys = ep->y_scale;
      for (; j < n_cnt; j++) {
        int32_t q = pie_fpu_round_i32(pie_i64_to_f32((int64_t)acc[j] + col_const[j] + row_const) * fscale_oc) + out_zp;
        if (q < out_min) q = out_min; if (q > out_max) q = out_max;
        out_ptr[j] = ys * (float)(q - out_zp);
      }
      break;
    }
  }
}

__attribute__((noinline)) void pie_epilogue_ncl_row_u8_u32(
    const uint32_t *acc, const int64_t *col_const,
    const PieRequantParams *rp, float fscale_oc,
    int64_t row_const, int n_cnt, const PieEpilogue *ep,

    void *out_base, size_t out_offset) {
  const int32_t out_zp  = ep->out_zp;
  const int32_t out_min = ep->out_min;
  const int32_t out_max = ep->out_max;

  const bool can_i32 = pie_row_fits_i32(row_const, col_const, n_cnt);
  const int32_t row32 = (int32_t)row_const;
  
  int j = 0;

  switch (ep->mode) {
    case PIE_EPILOGUE_INT: {
      uint8_t *out_ptr = (uint8_t *)out_base + out_offset;
      const int32_t mult = rp->mult;
      const int64_t half = rp->half;
      const int r_hi_shift = rp->r_hi_shift;
      if (__builtin_expect(rp->right_ge_1, 1) && ((uintptr_t)out_ptr & 3) == 0) {
        uint32_t *o32 = (uint32_t *)out_ptr;
        for (; j + 4 <= n_cnt; j += 4) {
          int64_t t0 = (int64_t)acc[j + 0] + col_const[j + 0] + row_const;
          int64_t t1 = (int64_t)acc[j + 1] + col_const[j + 1] + row_const;
          int64_t t2 = (int64_t)acc[j + 2] + col_const[j + 2] + row_const;
          int64_t t3 = (int64_t)acc[j + 3] + col_const[j + 3] + row_const;
          int32_t r0, r1, r2, r3;
          if (__builtin_expect(((int64_t)(int32_t)t0 == t0) & ((int64_t)(int32_t)t1 == t1) &
                               ((int64_t)(int32_t)t2 == t2) & ((int64_t)(int32_t)t3 == t3), 1)) {
            #ifdef REQUANT_SIMPLE_MUL_SHIFT
              int64_t p0 = (int64_t)(int32_t)t0 * mult; p0 += half + (p0 >> 63); r0 = (int32_t)(p0 >> r_hi_shift) + out_zp;
              int64_t p1 = (int64_t)(int32_t)t1 * mult; p1 += half + (p1 >> 63); r1 = (int32_t)(p1 >> r_hi_shift) + out_zp;
              int64_t p2 = (int64_t)(int32_t)t2 * mult; p2 += half + (p2 >> 63); r2 = (int32_t)(p2 >> r_hi_shift) + out_zp;
              int64_t p3 = (int64_t)(int32_t)t3 * mult; p3 += half + (p3 >> 63); r3 = (int32_t)(p3 >> r_hi_shift) + out_zp;
            #else
              int64_t p0 = (int64_t)(int32_t)t0 * mult; p0 += half + (p0 >> 63); r0 = (((int32_t)(p0 >> 32)) >> r_hi_shift) + out_zp;
              int64_t p1 = (int64_t)(int32_t)t1 * mult; p1 += half + (p1 >> 63); r1 = (((int32_t)(p1 >> 32)) >> r_hi_shift) + out_zp;
              int64_t p2 = (int64_t)(int32_t)t2 * mult; p2 += half + (p2 >> 63); r2 = (((int32_t)(p2 >> 32)) >> r_hi_shift) + out_zp;
              int64_t p3 = (int64_t)(int32_t)t3 * mult; p3 += half + (p3 >> 63); r3 = (((int32_t)(p3 >> 32)) >> r_hi_shift) + out_zp;
            #endif
            if (r0 < out_min) r0 = out_min; if (r0 > out_max) r0 = out_max;
            if (r1 < out_min) r1 = out_min; if (r1 > out_max) r1 = out_max;
            if (r2 < out_min) r2 = out_min; if (r2 > out_max) r2 = out_max;
            if (r3 < out_min) r3 = out_min; if (r3 > out_max) r3 = out_max;
          } else {
            r0 = pie_apply_requant_i64(t0, rp, out_zp, out_min, out_max);
            r1 = pie_apply_requant_i64(t1, rp, out_zp, out_min, out_max);
            r2 = pie_apply_requant_i64(t2, rp, out_zp, out_min, out_max);
            r3 = pie_apply_requant_i64(t3, rp, out_zp, out_min, out_max);
          }
          o32[j >> 2] = ((uint32_t)(uint8_t)r0) | (((uint32_t)(uint8_t)r1) << 8) |
                        (((uint32_t)(uint8_t)r2) << 16) | (((uint32_t)(uint8_t)r3) << 24);
        }
      }
      for (; j < n_cnt; j++) {
        out_ptr[j] = (uint8_t)pie_apply_requant_i64((int64_t)acc[j] + col_const[j] + row_const, rp, out_zp, out_min, out_max);
      }
      break;
    }


    case PIE_EPILOGUE_LUT: {
      uint8_t *out_ptr = (uint8_t *)out_base + out_offset;
      const uint8_t *lut = (const uint8_t *)ep->lut;
      const int32_t lo = (out_min < 0) ? 0 : out_min;
      const int32_t hi = (out_max > 255) ? 255 : out_max;
      if (can_i32 && ((uintptr_t)out_ptr & 3) == 0) {
        uint32_t *o32 = (uint32_t *)out_ptr;
        for (; j + 4 <= n_cnt; j += 4) {
          int32_t v0 = pie_apply_requant_i32((int32_t)acc[j + 0] + (int32_t)col_const[j + 0] + row32, rp, out_zp, lo, hi);
          int32_t v1 = pie_apply_requant_i32((int32_t)acc[j + 1] + (int32_t)col_const[j + 1] + row32, rp, out_zp, lo, hi);
          int32_t v2 = pie_apply_requant_i32((int32_t)acc[j + 2] + (int32_t)col_const[j + 2] + row32, rp, out_zp, lo, hi);
          int32_t v3 = pie_apply_requant_i32((int32_t)acc[j + 3] + (int32_t)col_const[j + 3] + row32, rp, out_zp, lo, hi);
          o32[j >> 2] = ((uint32_t)lut[v0]) | (((uint32_t)lut[v1]) << 8) |
                        (((uint32_t)lut[v2]) << 16) | (((uint32_t)lut[v3]) << 24);
        }
      }
      for (; j < n_cnt; j++) {
        int32_t v = can_i32
          ? pie_apply_requant_i32((int32_t)acc[j] + (int32_t)col_const[j] + row32, rp, out_zp, lo, hi)
          : pie_apply_requant_i64((int64_t)acc[j] + col_const[j] + row_const, rp, out_zp, lo, hi);
        out_ptr[j] = lut[v];
      }
      break;
    }

    case PIE_EPILOGUE_FLUT: {
      uint8_t *out_ptr = (uint8_t *)out_base + out_offset;
      const uint8_t *lut = (const uint8_t *)ep->lut;
      const int32_t lo = (out_min < 0) ? 0 : out_min;
      const int32_t hi = (out_max > 255) ? 255 : out_max;
      if (((uintptr_t)out_ptr & 3) == 0) {
        uint32_t *o32 = (uint32_t *)out_ptr;
        for (; j + 4 <= n_cnt; j += 4) {
          int32_t v0 = pie_fpu_round_i32(pie_i64_to_f32((int64_t)acc[j + 0] + col_const[j + 0] + row_const) * fscale_oc) + out_zp;
          int32_t v1 = pie_fpu_round_i32(pie_i64_to_f32((int64_t)acc[j + 1] + col_const[j + 1] + row_const) * fscale_oc) + out_zp;
          int32_t v2 = pie_fpu_round_i32(pie_i64_to_f32((int64_t)acc[j + 2] + col_const[j + 2] + row_const) * fscale_oc) + out_zp;
          int32_t v3 = pie_fpu_round_i32(pie_i64_to_f32((int64_t)acc[j + 3] + col_const[j + 3] + row_const) * fscale_oc) + out_zp;
          if (v0 < lo) v0 = lo; if (v0 > hi) v0 = hi;
          if (v1 < lo) v1 = lo; if (v1 > hi) v1 = hi;
          if (v2 < lo) v2 = lo; if (v2 > hi) v2 = hi;
          if (v3 < lo) v3 = lo; if (v3 > hi) v3 = hi;
          o32[j >> 2] = ((uint32_t)lut[v0]) | (((uint32_t)lut[v1]) << 8) |
                        (((uint32_t)lut[v2]) << 16) | (((uint32_t)lut[v3]) << 24);
        }
      }
      for (; j < n_cnt; j++) {
        int32_t v = pie_fpu_round_i32(pie_i64_to_f32((int64_t)acc[j] + col_const[j] + row_const) * fscale_oc) + out_zp;
        if (v < lo) v = lo; if (v > hi) v = hi;
        out_ptr[j] = lut[v];
      }
      break;
    }
    case PIE_EPILOGUE_FSCALE: {
      uint8_t *out_ptr = (uint8_t *)out_base + out_offset;
      if (((uintptr_t)out_ptr & 3) == 0) {
        uint32_t *o32 = (uint32_t *)out_ptr;
        for (; j + 4 <= n_cnt; j += 4) {
          int32_t v0 = pie_fpu_round_i32(pie_i64_to_f32((int64_t)acc[j + 0] + col_const[j + 0] + row_const) * fscale_oc) + out_zp;
          int32_t v1 = pie_fpu_round_i32(pie_i64_to_f32((int64_t)acc[j + 1] + col_const[j + 1] + row_const) * fscale_oc) + out_zp;
          int32_t v2 = pie_fpu_round_i32(pie_i64_to_f32((int64_t)acc[j + 2] + col_const[j + 2] + row_const) * fscale_oc) + out_zp;
          int32_t v3 = pie_fpu_round_i32(pie_i64_to_f32((int64_t)acc[j + 3] + col_const[j + 3] + row_const) * fscale_oc) + out_zp;
          if (v0 < out_min) v0 = out_min; if (v0 > out_max) v0 = out_max;
          if (v1 < out_min) v1 = out_min; if (v1 > out_max) v1 = out_max;
          if (v2 < out_min) v2 = out_min; if (v2 > out_max) v2 = out_max;
          if (v3 < out_min) v3 = out_min; if (v3 > out_max) v3 = out_max;
          o32[j >> 2] = ((uint32_t)(uint8_t)v0) | (((uint32_t)(uint8_t)v1) << 8) |
                        (((uint32_t)(uint8_t)v2) << 16) | (((uint32_t)(uint8_t)v3) << 24);
        }
      }
      for (; j < n_cnt; j++) {
        int32_t v = pie_fpu_round_i32(pie_i64_to_f32((int64_t)acc[j] + col_const[j] + row_const) * fscale_oc) + out_zp;
        if (v < out_min) v = out_min; if (v > out_max) v = out_max;
        out_ptr[j] = (uint8_t)v;
      }
      break;
    }

    case PIE_EPILOGUE_F32: {
      float *out_ptr = (float *)out_base + out_offset;
      if (ep->fbias) {
      const float fb_oc = ep->fbias[0];
      for (; j < n_cnt; j++) {
        out_ptr[j] = fmaf(pie_i64_to_f32((int64_t)acc[j] + col_const[j] + row_const), fscale_oc, fb_oc);
      }
    } else {
        for (; j < n_cnt; j++) {
          out_ptr[j] = pie_i64_to_f32((int64_t)acc[j] + col_const[j] + row_const) * fscale_oc;
        }
      }
      break;
    }

    case PIE_EPILOGUE_DQ: {
      float *out_ptr = (float *)out_base + out_offset;
      const float ys = ep->y_scale;
      if (can_i32) {
        for (; j < n_cnt; j++) {
          int32_t q = pie_apply_requant_i32((int32_t)acc[j] + (int32_t)col_const[j] + row32, rp, out_zp, out_min, out_max);
          out_ptr[j] = ys * (float)(q - out_zp);
        }
      } else {
        for (; j < n_cnt; j++) {
          int32_t q = pie_apply_requant_i64((int64_t)acc[j] + col_const[j] + row_const, rp, out_zp, out_min, out_max);
          out_ptr[j] = ys * (float)(q - out_zp);
        }
      }
      break;
    }


    case PIE_EPILOGUE_FSCALE_DQ: {
      float *out_ptr = (float *)out_base + out_offset;
      const float ys = ep->y_scale;
      for (; j < n_cnt; j++) {
        int32_t q = pie_fpu_round_i32(pie_i64_to_f32((int64_t)acc[j] + col_const[j] + row_const) * fscale_oc) + out_zp;
        if (q < out_min) q = out_min; if (q > out_max) q = out_max;
        out_ptr[j] = ys * (float)(q - out_zp);
      }
      break;
    }
  }
}

__attribute__((noinline)) void pie_epilogue_ncl_row_s16_i64(
    const int64_t *acc, const int64_t *col_const,
    const PieRequantParams *rp, float fscale_oc,
    int64_t row_const, int n_cnt, const PieEpilogue *ep,
    void *out_base, size_t out_offset) {
  const int32_t out_zp  = ep->out_zp;
  const int32_t out_min = ep->out_min;
  const int32_t out_max = ep->out_max;
  int j = 0;

  switch (ep->mode) {
    case PIE_EPILOGUE_INT: {
      int16_t *out_ptr = (int16_t *)out_base + out_offset;
      if (((uintptr_t)out_ptr & 3) == 0) {
        uint32_t *o32 = (uint32_t *)out_ptr;
        for (; j + 2 <= n_cnt; j += 2) {
          uint32_t h0 = (uint16_t)(int16_t)pie_apply_requant_i64(acc[j + 0] + col_const[j + 0] + row_const, rp, out_zp, out_min, out_max);
          uint32_t h1 = (uint16_t)(int16_t)pie_apply_requant_i64(acc[j + 1] + col_const[j + 1] + row_const, rp, out_zp, out_min, out_max);
          o32[j >> 1] = h0 | (h1 << 16);
        }
      }
      for (; j < n_cnt; j++) {
        out_ptr[j] = (int16_t)pie_apply_requant_i64(acc[j] + col_const[j] + row_const, rp, out_zp, out_min, out_max);
      }
      break;
    }
    case PIE_EPILOGUE_FSCALE: {
      int16_t *out_ptr = (int16_t *)out_base + out_offset;
      for (; j < n_cnt; j++) {
        int32_t v = pie_fpu_round_i32(pie_i64_to_f32(acc[j] + col_const[j] + row_const) * fscale_oc) + out_zp;
        if (v < out_min) v = out_min; if (v > out_max) v = out_max;
        out_ptr[j] = (int16_t)v;
      }
      break;
    }
    case PIE_EPILOGUE_LUT: {
      int16_t *out_ptr = (int16_t *)out_base + out_offset;
      const int16_t *lut = (const int16_t *)ep->lut;
      const int32_t lo = (out_min < -32768) ? -32768 : out_min;
      const int32_t hi = (out_max >  32767) ?  32767 : out_max;
      for (; j < n_cnt; j++) {
        int32_t v = pie_apply_requant_i64(acc[j] + col_const[j] + row_const, rp, out_zp, lo, hi);
        out_ptr[j] = pie_lut_lookup_s16(v, lut);
      }
      break;
    }
    case PIE_EPILOGUE_FLUT: {
      int16_t *out_ptr = (int16_t *)out_base + out_offset;
      const int16_t *lut = (const int16_t *)ep->lut;
      const int32_t lo = (out_min < -32768) ? -32768 : out_min;
      const int32_t hi = (out_max >  32767) ?  32767 : out_max;
      for (; j < n_cnt; j++) {
        int32_t v = pie_fpu_round_i32(pie_i64_to_f32(acc[j] + col_const[j] + row_const) * fscale_oc) + out_zp;
        if (v < lo) v = lo; if (v > hi) v = hi;
        out_ptr[j] = pie_lut_lookup_s16(v, lut);
      }
      break;
    }
    case PIE_EPILOGUE_F32: {
      float *out_ptr = (float *)out_base + out_offset;
      if (ep->fbias) {
      const float fb_oc = ep->fbias[0];
      for (; j < n_cnt; j++) {
        out_ptr[j] = fmaf(pie_i64_to_f32(acc[j] + col_const[j] + row_const), fscale_oc, fb_oc);
      }
    } else {
        for (; j < n_cnt; j++) {
          out_ptr[j] = pie_i64_to_f32(acc[j] + col_const[j] + row_const) * fscale_oc;
        }
      }
      break;
    }
    case PIE_EPILOGUE_DQ: {
      float *out_ptr = (float *)out_base + out_offset;
      const float ys = ep->y_scale;
      for (; j < n_cnt; j++) {
        int32_t q = pie_apply_requant_i64(acc[j] + col_const[j] + row_const, rp, out_zp, out_min, out_max);
        out_ptr[j] = ys * (float)(q - out_zp);
      }
      break;
    }
    case PIE_EPILOGUE_FSCALE_DQ: {
      float *out_ptr = (float *)out_base + out_offset;
      const float ys = ep->y_scale;
      for (; j < n_cnt; j++) {
        int32_t q = pie_fpu_round_i32(pie_i64_to_f32(acc[j] + col_const[j] + row_const) * fscale_oc) + out_zp;
        if (q < out_min) q = out_min; if (q > out_max) q = out_max;
        out_ptr[j] = ys * (float)(q - out_zp);
      }
      break;
    }
  }
}

