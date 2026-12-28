#include "esp32_p4_conv1d_ncl_simd.h"
#include "esp32_p4_pie_common.h"

static bool validate_epilogue(const PieEpilogue *ep) {
  if (!ep) return false;
  switch (ep->mode) {
    case PIE_EPILOGUE_INT:
    case PIE_EPILOGUE_DQ:
      return (ep->out_mult != NULL && ep->out_shift != NULL);
    case PIE_EPILOGUE_LUT:
      return (ep->out_mult != NULL && ep->out_shift != NULL && ep->lut != NULL);
    case PIE_EPILOGUE_FLUT:
      return (ep->fscale != NULL && ep->lut != NULL);
    case PIE_EPILOGUE_FSCALE:
    case PIE_EPILOGUE_F32:
    case PIE_EPILOGUE_FSCALE_DQ:
      return (ep->fscale != NULL);
  }
  return false;
}

static void pack_ncl_input_tile16(const uint8_t *x_b, uint8_t *b_dst,
                                  int k_blk, int k_len, int t_start, int t_cnt,
                                  int in_len, int kernel_size, int in_ch,
                                  int stride, int pad_left, int dilation,
                                  bool filter_oiw, uint8_t pad_byte) {
  int k_pad = (k_len + 15) & ~15, rem = k_len, kk = 0;
  if (filter_oiw) {
    int ic = k_blk / kernel_size, kw = k_blk % kernel_size;
    while (rem > 0) {
      int kw_end = (kw + rem < kernel_size) ? (kw + rem) : kernel_size;
      const uint8_t *x_ic = x_b + (size_t)ic * in_len;
      for (; kw < kw_end; kw++, kk++, rem--) {
        uint8_t *d = b_dst + (size_t)kk * 16;
        int t_in0 = t_start * stride - pad_left + kw * dilation;
        if (stride == 1 && t_in0 >= 0 && t_in0 + t_cnt <= in_len) {
          memcpy(d, x_ic + t_in0, (size_t)t_cnt);
        } else {
          for (int j = 0; j < t_cnt; j++) {
            int ti = t_in0 + j * stride;
            d[j] = ((unsigned)ti < (unsigned)in_len) ? x_ic[ti] : pad_byte;
          }
        }
        if (t_cnt < 16) memset(d + t_cnt, 0, (size_t)(16 - t_cnt));
      }
      ic++; kw = 0;
    }
  } else {
    int kw = k_blk / in_ch, ic = k_blk % in_ch;
    while (rem > 0) {
      int ic_end = (ic + rem < in_ch) ? (ic + rem) : in_ch;
      int t_in0 = t_start * stride - pad_left + kw * dilation;
      for (; ic < ic_end; ic++, kk++, rem--) {
        const uint8_t *x_ic = x_b + (size_t)ic * in_len;
        uint8_t *d = b_dst + (size_t)kk * 16;
        if (stride == 1 && t_in0 >= 0 && t_in0 + t_cnt <= in_len) {
          memcpy(d, x_ic + t_in0, (size_t)t_cnt);
        } else {
          for (int j = 0; j < t_cnt; j++) {
            int ti = t_in0 + j * stride;
            d[j] = ((unsigned)ti < (unsigned)in_len) ? x_ic[ti] : pad_byte;
          }
        }
        if (t_cnt < 16) memset(d + t_cnt, 0, (size_t)(16 - t_cnt));
      }
      kw++; ic = 0;
    }
  }
  if (k_pad > k_len) memset(b_dst + (size_t)k_len * 16, 0, (size_t)(k_pad - k_len) * 16);
}

static void pack_ncl_filter_rows(const uint8_t *W, uint8_t *a_sram,
                                 int oc_blk, int m_cnt, int k_blk, int k_len,
                                 int K_tot, int out_ch, bool filter_oiw) {
  int k_pad = (k_len + 15) & ~15;
  for (int mi = 0; mi < m_cnt; mi++) {
    uint8_t *ad = a_sram + (size_t)mi * k_pad;
    if (filter_oiw) {
      memcpy(ad, W + (size_t)(oc_blk + mi) * K_tot + k_blk, (size_t)k_len);
    } else {
      const uint8_t *ws = W + (size_t)k_blk * out_ch + (oc_blk + mi);
      for (int kk = 0; kk < k_len; kk++) ad[kk] = ws[(size_t)kk * out_ch];
    }
    if (k_pad > k_len) memset(ad + k_len, 0, (size_t)(k_pad - k_len));
  }
}

static void pack_ncl_as_nlc_row(const uint8_t *x_b, uint8_t *ad,
                                int t_out, int k_blk, int k_len, int in_len,
                                int kernel_size, int in_ch, int stride, int pad_left,
                                int dilation, bool filter_oiw, uint8_t pad_byte, int k_pad) {
  int rem = k_len, kk = 0;
  if (filter_oiw) {
    int ic = k_blk / kernel_size, kw = k_blk % kernel_size;
    while (rem > 0) {
      int kw_end = (kw + rem < kernel_size) ? (kw + rem) : kernel_size;
      const uint8_t *x_ic = x_b + (size_t)ic * in_len;
      for (; kw < kw_end; kw++, kk++, rem--) {
        int ti = t_out * stride - pad_left + kw * dilation;
        ad[kk] = ((unsigned)ti < (unsigned)in_len) ? x_ic[ti] : pad_byte;
      }
      ic++; kw = 0;
    }
  } else {
    int kw = k_blk / in_ch, ic = k_blk % in_ch;
    while (rem > 0) {
      int ic_end = (ic + rem < in_ch) ? (ic + rem) : in_ch;
      int ti = t_out * stride - pad_left + kw * dilation;
      if ((unsigned)ti < (unsigned)in_len) {
        for (; ic < ic_end; ic++, kk++, rem--) ad[kk] = x_b[(size_t)ic * in_len + ti];
      } else {
        int take = ic_end - ic;
        memset(ad + kk, pad_byte, (size_t)take);
        kk += take; rem -= take;
      }
      kw++; ic = 0;
    }
  }
  if (k_pad > k_len) memset(ad + k_len, 0, (size_t)(k_pad - k_len));
}

static void pack_filter_tile16_oc(const uint8_t *W, uint8_t *w_dst,
                                  int k_blk, int k_len, int oc_start, int oc_cnt,
                                  int K_tot, int out_ch, bool filter_oiw) {
  int k_pad = (k_len + 15) & ~15;
  if (!filter_oiw) {
    const uint8_t *w_src = W + (size_t)k_blk * out_ch + oc_start;
    for (int kk = 0; kk < k_len; kk++) {
      uint8_t *d = w_dst + (size_t)kk * 16;
      memcpy(d, w_src + (size_t)kk * out_ch, (size_t)oc_cnt);
      if (oc_cnt < 16) memset(d + oc_cnt, 0, (size_t)(16 - oc_cnt));
    }
  } else {
    int k16 = k_len & ~15;
    if (oc_cnt == 16) {
      for (int g = 0; g < 16; g += 4) {
        const uint8_t *r0 = W + (size_t)(oc_start + g + 0) * K_tot + k_blk;
        const uint8_t *r1 = W + (size_t)(oc_start + g + 1) * K_tot + k_blk;
        const uint8_t *r2 = W + (size_t)(oc_start + g + 2) * K_tot + k_blk;
        const uint8_t *r3 = W + (size_t)(oc_start + g + 3) * K_tot + k_blk;
        for (int kk = 0; kk < k16; kk += 16) {
          pie_transpose_4x16(r0 + kk, r1 + kk, r2 + kk, r3 + kk, w_dst + (size_t)kk * 16 + g);
        }
      }
      for (int kk = k16; kk < k_len; kk++) {
        uint8_t *d = w_dst + (size_t)kk * 16;
        for (int g = 0; g < 16; g++) d[g] = W[(size_t)(oc_start + g) * K_tot + k_blk + kk];
      }
    } else {
      for (int kk = 0; kk < k_len; kk++) {
        uint8_t *d = w_dst + (size_t)kk * 16;
        for (int g = 0; g < oc_cnt; g++) d[g] = W[(size_t)(oc_start + g) * K_tot + k_blk + kk];
        memset(d + oc_cnt, 0, (size_t)(16 - oc_cnt));
      }
    }
  }
  if (k_pad > k_len) memset(w_dst + (size_t)k_len * 16, 0, (size_t)(k_pad - k_len) * 16);
}

/* ============================================================================
 * Core Runners: Conv1D NCL S8 & U8 (Regime A: out_len>=16, Regime B: out_len<16)
 * ============================================================================ */
static int conv1d_ncl_s8_core(const int8_t *input, const int8_t *filter, const int32_t *bias, void *output,
                              int batch, int in_ch, int in_len, int out_ch,
                              int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                              bool filter_oiw, int32_t in_zp, int32_t filt_zp, const PieEpilogue *ep,
                              void *a_scratch, size_t a_scratch_bytes,
                              void *b_scratch, size_t b_scratch_bytes,
                              void *acc_scratch, size_t acc_scratch_bytes) {
  if (!input || !filter || !output || !validate_epilogue(ep)) return -1;
  if (batch <= 0 || in_ch <= 0 || in_len <= 0 || out_ch <= 0 ||
      kernel_size <= 0 || stride <= 0 || pad_left < 0 || pad_right < 0 || dilation <= 0) return -1;
  int eff_k = dilation * (kernel_size - 1) + 1;
  int num = in_len + pad_left + pad_right - eff_k;
  if (num < 0) return -1;
  int out_len = num / stride + 1;

  uint8_t *a_raw = NULL, *b_raw = NULL, *acc_raw = NULL;
  size_t a_avail = 0, b_avail = 0, acc_avail = 0;
  if (!pie_align_scratch_16(a_scratch, a_scratch_bytes, &a_raw, &a_avail) ||
      !pie_align_scratch_16(b_scratch, b_scratch_bytes, &b_raw, &b_avail) ||
      !pie_align_scratch_16(acc_scratch, acc_scratch_bytes, &acc_raw, &acc_avail)) return -1;
  if (a_avail < 48 || b_avail < 288 || acc_avail < 64) return -1;

  pie_ensure_enabled();
  const int K_tot = in_ch * kernel_size;

  if (in_zp < -127 || in_zp > 128) {
    for (int b = 0; b < batch; b++) {
      const int8_t *x_b = input + (size_t)b * in_ch * in_len;
      for (int oc = 0; oc < out_ch; oc++) {
        for (int t = 0; t < out_len; t++) {
          int64_t acc = bias ? bias[oc] : 0;
          for (int ic = 0; ic < in_ch; ic++) {
            for (int kw = 0; kw < kernel_size; kw++) {
              int ti = t * stride - pad_left + kw * dilation;
              if ((unsigned)ti < (unsigned)in_len) {
                int32_t wv = filter_oiw ? filter[(size_t)oc * K_tot + (size_t)ic * kernel_size + kw]
                                        : filter[((size_t)kw * in_ch + ic) * out_ch + oc];
                acc += (int64_t)(x_b[(size_t)ic * in_len + ti] + in_zp) * (int64_t)(wv + filt_zp);
              }
            }
          }
          pie_epilogue_store_scalar_s8(acc, oc, ep, output, ((size_t)b * out_ch + oc) * out_len + t);
        }
      }
    }
    return 0;
  }

  const uint8_t pad_byte = (uint8_t)(int8_t)(-in_zp);
  const bool need_acc64 = (K_tot > 65536);
  const int acc_elem_bytes = need_acc64 ? 12 : 4;
  const bool use_int_rp = (ep->mode == PIE_EPILOGUE_INT ||
                         ep->mode == PIE_EPILOGUE_LUT ||
                         ep->mode == PIE_EPILOGUE_DQ);
  int8_t  *a_sram  = (int8_t *)a_raw;
  int8_t  *b_sram  = (int8_t *)b_raw;
  int32_t *acc_blk = (int32_t *)acc_raw;

  /* Regime B: out_len < 16 && out_ch >= 16 -> stage NCL -> NLC across out_ch */
  if (out_len < 16 && out_ch >= 16) {
    int BM = 0, BN = 0, BK = 0;
    if (!pie_choose_tile_dims(out_len, K_tot, out_ch, a_avail, b_avail, acc_avail, acc_elem_bytes, false, &BM, &BN, &BK)) return -1;
    int64_t *acc64 = need_acc64 ? (int64_t *)(acc_raw + (size_t)BM * BN * 4) : NULL;
    int64_t sum_b_panel[64], sum_a_blk[16];

    for (int n_blk = 0; n_blk < out_ch; n_blk += BN) {
      int n_cnt = (out_ch - n_blk < BN) ? (out_ch - n_blk) : BN;
      int n_tiles = (n_cnt + 15) >> 4, bn_stride = n_tiles << 4;
      int acc_stride_bytes = bn_stride * (int)sizeof(int32_t);
      if (in_zp != 0) memset(sum_b_panel, 0, (size_t)n_cnt * sizeof(int64_t));

      for (int b = 0; b < batch; b++) {
        const uint8_t *x_b = (const uint8_t *)input + (size_t)b * in_ch * in_len;
        for (int m_blk = 0; m_blk < out_len; m_blk += BM) {
          int m_cnt = (out_len - m_blk < BM) ? (out_len - m_blk) : BM;
          if (filt_zp != 0) memset(sum_a_blk, 0, (size_t)m_cnt * sizeof(int64_t));
          if (acc64)        memset(acc64, 0, (size_t)m_cnt * bn_stride * sizeof(int64_t));

          for (int k_blk = 0; k_blk < K_tot; k_blk += BK) {
            int k_len = (K_tot - k_blk < BK) ? (K_tot - k_blk) : BK;
            int k_pad = (k_len + 15) & ~15, k16 = k_pad >> 4;
            for (int mi = 0; mi < m_cnt; mi++) {
              int8_t *ad = a_sram + (size_t)mi * k_pad;
              pack_ncl_as_nlc_row(x_b, (uint8_t *)ad, m_blk + mi, k_blk, k_len, in_len,
                                  kernel_size, in_ch, stride, pad_left, dilation, filter_oiw, pad_byte, k_pad);
              if (filt_zp != 0) sum_a_blk[mi] += (int64_t)filt_zp * (int64_t)pie_sum_s8_aligned16(ad, k16);
            }
            for (int t = 0; t < n_tiles; t++) {
              int nt = t << 4, n_rem = (n_cnt - nt < 16) ? (n_cnt - nt) : 16;
              uint8_t *b_dst = (uint8_t *)b_sram + (size_t)t * k_pad * 16;
              if (K_tot > BK || (b == 0 && m_blk == 0)) {
                pack_filter_tile16_oc((const uint8_t *)filter, b_dst, k_blk, k_len, n_blk + nt, n_rem, K_tot, out_ch, filter_oiw);
                if (in_zp != 0 && b == 0 && m_blk == 0) {
                  __attribute__((aligned(16))) int32_t sb16[16];
                  pie_sumb16_s8_packed((const int8_t *)b_dst, k_pad, sb16);
                  for (int j = 0; j < n_rem; j++) sum_b_panel[nt + j] += sb16[j];
                }
              }
              if (acc64 || k_blk == 0) pie_gemm_mblk16_s8_vsmulas(a_sram, (const int8_t *)b_dst, k16, m_cnt, acc_blk + nt, acc_stride_bytes);
              else                     pie_gemm_mblk16_s8_acc_vsmulas(a_sram, (const int8_t *)b_dst, k16, m_cnt, acc_blk + nt, acc_stride_bytes);
            }
            if (acc64) {
              for (int mi = 0; mi < m_cnt; mi++) {
                const int32_t *src = acc_blk + (size_t)mi * bn_stride;
                int64_t *dst = acc64 + (size_t)mi * bn_stride;
                for (int j = 0; j < n_cnt; j++) dst[j] += src[j];
              }
            }
          }
          for (int mi = 0; mi < m_cnt; mi++) {
            int64_t row_c = (filt_zp != 0) ? sum_a_blk[mi] : 0;
            int t_out = m_blk + mi;
            for (int j = 0; j < n_cnt; j++) {
              int oc = n_blk + j;
              int64_t val = acc64 ? acc64[(size_t)mi * bn_stride + j] : (int64_t)acc_blk[(size_t)mi * bn_stride + j];
              int64_t col_c = (int64_t)(bias ? bias[oc] : 0) + (in_zp != 0 ? (int64_t)in_zp * sum_b_panel[j] : 0)
                            + (int64_t)K_tot * in_zp * filt_zp;
              pie_epilogue_store_scalar_s8(val + col_c + row_c, oc, ep, output, ((size_t)b * out_ch + oc) * out_len + t_out);
            }
          }
        }
      }
    }
    return 0;
  }

  /* Regime A: Native NCL (M = out_ch rows in a_sram, N = out_len cols in b_sram) */
  int BM = 0, BN = 0, BK = 0;
  if (!pie_choose_tile_dims(out_ch, K_tot, out_len, a_avail, b_avail, acc_avail, acc_elem_bytes, false, &BM, &BN, &BK)) return -1;
  int64_t *acc64 = need_acc64 ? (int64_t *)(acc_raw + (size_t)BM * BN * 4) : NULL;
  PieRequantParams rps_oc[64];
  int64_t sum_w_blk[64], col_const[64];

  if (K_tot <= BK) {
    int k_pad = (K_tot + 15) & ~15, k16 = k_pad >> 4;
    for (int m_blk = 0; m_blk < out_ch; m_blk += BM) {
      int m_cnt = (out_ch - m_blk < BM) ? (out_ch - m_blk) : BM;
      pack_ncl_filter_rows((const uint8_t *)filter, (uint8_t *)a_sram, m_blk, m_cnt, 0, K_tot, K_tot, out_ch, filter_oiw);
      for (int mi = 0; mi < m_cnt; mi++) {
        int oc = m_blk + mi;
        if (use_int_rp) rps_oc[mi] = pie_make_requant_params(ep->out_mult[oc], ep->out_shift[oc]);
        sum_w_blk[mi] = (int64_t)(bias ? bias[oc] : 0)
                      + (in_zp != 0 ? (int64_t)in_zp * (int64_t)pie_sum_s8_aligned16(a_sram + (size_t)mi * k_pad, k16) : 0)
                      + (int64_t)K_tot * in_zp * filt_zp;
      }
      for (int b = 0; b < batch; b++) {
        const uint8_t *x_b = (const uint8_t *)input + (size_t)b * in_ch * in_len;
        for (int n_blk = 0; n_blk < out_len; n_blk += BN) {
          int n_cnt = (out_len - n_blk < BN) ? (out_len - n_blk) : BN;
          int n_tiles = (n_cnt + 15) >> 4, bn_stride = n_tiles << 4;
          int acc_stride_bytes = bn_stride * (int)sizeof(int32_t);
          for (int t = 0; t < n_tiles; t++) {
            int nt = t << 4, n_rem = (n_cnt - nt < 16) ? (n_cnt - nt) : 16;
            uint8_t *b_dst = (uint8_t *)b_sram + (size_t)t * k_pad * 16;
            pack_ncl_input_tile16(x_b, b_dst, 0, K_tot, n_blk + nt, n_rem, in_len, kernel_size, in_ch,
                                  stride, pad_left, dilation, filter_oiw, pad_byte);
            if (filt_zp != 0) {
              __attribute__((aligned(16))) int32_t sb16[16];
              pie_sumb16_s8_packed((const int8_t *)b_dst, k_pad, sb16);
              for (int j = 0; j < n_rem; j++) col_const[nt + j] = (int64_t)filt_zp * sb16[j];
            } else {
              memset(col_const + nt, 0, (size_t)n_rem * sizeof(int64_t));
            }
            pie_gemm_mblk16_s8_vsmulas(a_sram, (const int8_t *)b_dst, k16, m_cnt, acc_blk + nt, acc_stride_bytes);
          }
for (int mi = 0; mi < m_cnt; mi++) {
            int oc = m_blk + mi;
            float fsc = use_int_rp ? 0.0f : ep->fscale[oc];
            PieEpilogue ep_oc = *ep;
            if (ep_oc.fbias) ep_oc.fbias += oc;
            pie_epilogue_ncl_row_s8_i32(acc_blk + (size_t)mi * bn_stride, col_const, &rps_oc[mi], fsc,
                                        sum_w_blk[mi], n_cnt, &ep_oc, output, ((size_t)b * out_ch + oc) * out_len + n_blk);
          }
        }
      }
    }
  } else {
    for (int b = 0; b < batch; b++) {
      const uint8_t *x_b = (const uint8_t *)input + (size_t)b * in_ch * in_len;
      for (int n_blk = 0; n_blk < out_len; n_blk += BN) {
        int n_cnt = (out_len - n_blk < BN) ? (out_len - n_blk) : BN;
        int n_tiles = (n_cnt + 15) >> 4, bn_stride = n_tiles << 4;
        int acc_stride_bytes = bn_stride * (int)sizeof(int32_t);
        memset(col_const, 0, (size_t)n_cnt * sizeof(int64_t));

        for (int m_blk = 0; m_blk < out_ch; m_blk += BM) {
          int m_cnt = (out_ch - m_blk < BM) ? (out_ch - m_blk) : BM;
          for (int mi = 0; mi < m_cnt; mi++) {
            int oc = m_blk + mi;
            if (use_int_rp) rps_oc[mi] = pie_make_requant_params(ep->out_mult[oc], ep->out_shift[oc]);
            sum_w_blk[mi] = (int64_t)(bias ? bias[oc] : 0) + (int64_t)K_tot * in_zp * filt_zp;
          }
          if (acc64) memset(acc64, 0, (size_t)m_cnt * bn_stride * sizeof(int64_t));

          for (int k_blk = 0; k_blk < K_tot; k_blk += BK) {
            int k_len = (K_tot - k_blk < BK) ? (K_tot - k_blk) : BK;
            int k_pad = (k_len + 15) & ~15, k16 = k_pad >> 4;
            pack_ncl_filter_rows((const uint8_t *)filter, (uint8_t *)a_sram, m_blk, m_cnt, k_blk, k_len, K_tot, out_ch, filter_oiw);
            if (in_zp != 0) {
              for (int mi = 0; mi < m_cnt; mi++) sum_w_blk[mi] += (int64_t)in_zp * (int64_t)pie_sum_s8_aligned16(a_sram + (size_t)mi * k_pad, k16);
            }
            for (int t = 0; t < n_tiles; t++) {
              int nt = t << 4, n_rem = (n_cnt - nt < 16) ? (n_cnt - nt) : 16;
              uint8_t *b_dst = (uint8_t *)b_sram + (size_t)t * k_pad * 16;
              pack_ncl_input_tile16(x_b, b_dst, k_blk, k_len, n_blk + nt, n_rem, in_len, kernel_size, in_ch,
                                    stride, pad_left, dilation, filter_oiw, pad_byte);
              if (filt_zp != 0 && m_blk == 0) {
                __attribute__((aligned(16))) int32_t sb16[16];
                pie_sumb16_s8_packed((const int8_t *)b_dst, k_pad, sb16);
                for (int j = 0; j < n_rem; j++) col_const[nt + j] += (int64_t)filt_zp * sb16[j];
              }
              if (acc64 || k_blk == 0) pie_gemm_mblk16_s8_vsmulas(a_sram, (const int8_t *)b_dst, k16, m_cnt, acc_blk + nt, acc_stride_bytes);
              else                     pie_gemm_mblk16_s8_acc_vsmulas(a_sram, (const int8_t *)b_dst, k16, m_cnt, acc_blk + nt, acc_stride_bytes);
            }
            if (acc64) {
              for (int mi = 0; mi < m_cnt; mi++) {
                const int32_t *src = acc_blk + (size_t)mi * bn_stride;
                int64_t *dst = acc64 + (size_t)mi * bn_stride;
                for (int j = 0; j < n_cnt; j++) dst[j] += src[j];
              }
            }
          }
          for (int mi = 0; mi < m_cnt; mi++) {
            int oc = m_blk + mi;
            size_t y_off = ((size_t)b * out_ch + oc) * out_len + n_blk;
            if (!acc64) {
              float fsc = use_int_rp ? 0.0f : ep->fscale[oc];
              PieEpilogue ep_oc = *ep;
              if (ep_oc.fbias) ep_oc.fbias += oc;
              pie_epilogue_ncl_row_s8_i32(acc_blk + (size_t)mi * bn_stride, col_const, &rps_oc[mi], fsc,
                                          sum_w_blk[mi], n_cnt, &ep_oc, output, y_off);
            } else {
              const int64_t *row64 = acc64 + (size_t)mi * bn_stride;
              for (int j = 0; j < n_cnt; j++) pie_epilogue_store_scalar_s8(row64[j] + col_const[j] + sum_w_blk[mi], oc, ep, output, y_off + j);
            }
          }
        }
      }
    }
  }
  return 0;
}

static int conv1d_ncl_u8_core(const uint8_t *input, const uint8_t *filter, const int32_t *bias, void *output,
                              int batch, int in_ch, int in_len, int out_ch,
                              int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                              bool filter_oiw, int32_t in_zp, int32_t filt_zp, const PieEpilogue *ep,
                              void *a_scratch, size_t a_scratch_bytes,
                              void *b_scratch, size_t b_scratch_bytes,
                              void *acc_scratch, size_t acc_scratch_bytes) {
  if (!input || !filter || !output || !validate_epilogue(ep)) return -1;
  if (batch <= 0 || in_ch <= 0 || in_len <= 0 || out_ch <= 0 ||
      kernel_size <= 0 || stride <= 0 || pad_left < 0 || pad_right < 0 || dilation <= 0) return -1;
  int eff_k = dilation * (kernel_size - 1) + 1;
  int num = in_len + pad_left + pad_right - eff_k;
  if (num < 0) return -1;
  int out_len = num / stride + 1;

  uint8_t *a_raw = NULL, *b_raw = NULL, *acc_raw = NULL;
  size_t a_avail = 0, b_avail = 0, acc_avail = 0;
  if (!pie_align_scratch_16(a_scratch, a_scratch_bytes, &a_raw, &a_avail) ||
      !pie_align_scratch_16(b_scratch, b_scratch_bytes, &b_raw, &b_avail) ||
      !pie_align_scratch_16(acc_scratch, acc_scratch_bytes, &acc_raw, &acc_avail)) return -1;
  if (a_avail < 48 || b_avail < 288 || acc_avail < 64) return -1;

  pie_ensure_enabled();
  const int K_tot = in_ch * kernel_size;

  if (in_zp < -255 || in_zp > 0) {
    for (int b = 0; b < batch; b++) {
      const uint8_t *x_b = input + (size_t)b * in_ch * in_len;
      for (int oc = 0; oc < out_ch; oc++) {
        for (int t = 0; t < out_len; t++) {
          int64_t acc = bias ? bias[oc] : 0;
          for (int ic = 0; ic < in_ch; ic++) {
            for (int kw = 0; kw < kernel_size; kw++) {
              int ti = t * stride - pad_left + kw * dilation;
              if ((unsigned)ti < (unsigned)in_len) {
                int32_t wv = filter_oiw ? filter[(size_t)oc * K_tot + (size_t)ic * kernel_size + kw]
                                        : filter[((size_t)kw * in_ch + ic) * out_ch + oc];
                acc += (int64_t)((int32_t)x_b[(size_t)ic * in_len + ti] + in_zp) * (int64_t)(wv + filt_zp);
              }
            }
          }
          pie_epilogue_store_scalar_u8(acc, oc, ep, output, ((size_t)b * out_ch + oc) * out_len + t);
        }
      }
    }
    return 0;
  }

  const uint8_t pad_byte = (uint8_t)(-in_zp);
  const bool need_acc64 = (K_tot > 16384);
  const int acc_elem_bytes = need_acc64 ? 12 : 4;
  const bool use_int_rp = (ep->mode == PIE_EPILOGUE_INT ||
                         ep->mode == PIE_EPILOGUE_LUT ||
                         ep->mode == PIE_EPILOGUE_DQ);
  uint8_t  *a_sram  = a_raw;
  uint8_t  *b_sram  = b_raw;
  uint32_t *acc_blk = (uint32_t *)acc_raw;

  if (out_len < 16 && out_ch >= 16) {
    int BM = 0, BN = 0, BK = 0;
    if (!pie_choose_tile_dims(out_len, K_tot, out_ch, a_avail, b_avail, acc_avail, acc_elem_bytes, false, &BM, &BN, &BK)) return -1;
    int64_t *acc64 = need_acc64 ? (int64_t *)(acc_raw + (size_t)BM * BN * 4) : NULL;
    int64_t sum_b_panel[64], sum_a_blk[16];

    for (int n_blk = 0; n_blk < out_ch; n_blk += BN) {
      int n_cnt = (out_ch - n_blk < BN) ? (out_ch - n_blk) : BN;
      int n_tiles = (n_cnt + 15) >> 4, bn_stride = n_tiles << 4;
      int acc_stride_bytes = bn_stride * (int)sizeof(uint32_t);
      if (in_zp != 0) memset(sum_b_panel, 0, (size_t)n_cnt * sizeof(int64_t));

      for (int b = 0; b < batch; b++) {
        const uint8_t *x_b = input + (size_t)b * in_ch * in_len;
        for (int m_blk = 0; m_blk < out_len; m_blk += BM) {
          int m_cnt = (out_len - m_blk < BM) ? (out_len - m_blk) : BM;
          if (filt_zp != 0) memset(sum_a_blk, 0, (size_t)m_cnt * sizeof(int64_t));
          if (acc64)        memset(acc64, 0, (size_t)m_cnt * bn_stride * sizeof(int64_t));

          for (int k_blk = 0; k_blk < K_tot; k_blk += BK) {
            int k_len = (K_tot - k_blk < BK) ? (K_tot - k_blk) : BK;
            int k_pad = (k_len + 15) & ~15, k16 = k_pad >> 4;
            for (int mi = 0; mi < m_cnt; mi++) {
              uint8_t *ad = a_sram + (size_t)mi * k_pad;
              pack_ncl_as_nlc_row(x_b, ad, m_blk + mi, k_blk, k_len, in_len,
                                  kernel_size, in_ch, stride, pad_left, dilation, filter_oiw, pad_byte, k_pad);
              if (filt_zp != 0) sum_a_blk[mi] += (int64_t)filt_zp * (int64_t)pie_sum_u8_aligned16(ad, k16);
            }
            for (int t = 0; t < n_tiles; t++) {
              int nt = t << 4, n_rem = (n_cnt - nt < 16) ? (n_cnt - nt) : 16;
              uint8_t *b_dst = b_sram + (size_t)t * k_pad * 16;
              if (K_tot > BK || (b == 0 && m_blk == 0)) {
                pack_filter_tile16_oc(filter, b_dst, k_blk, k_len, n_blk + nt, n_rem, K_tot, out_ch, filter_oiw);
                if (in_zp != 0 && b == 0 && m_blk == 0) {
                  __attribute__((aligned(16))) uint32_t sb16[16];
                  pie_sumb16_u8_packed(b_dst, k_pad, sb16);
                  for (int j = 0; j < n_rem; j++) sum_b_panel[nt + j] += sb16[j];
                }
              }
              if (acc64 || k_blk == 0) pie_gemm_mblk16_u8_vsmulas(a_sram, b_dst, k16, m_cnt, acc_blk + nt, acc_stride_bytes);
              else                     pie_gemm_mblk16_u8_acc_vsmulas(a_sram, b_dst, k16, m_cnt, acc_blk + nt, acc_stride_bytes);
            }
            if (acc64) {
              for (int mi = 0; mi < m_cnt; mi++) {
                const uint32_t *src = acc_blk + (size_t)mi * bn_stride;
                int64_t *dst = acc64 + (size_t)mi * bn_stride;
                for (int j = 0; j < n_cnt; j++) dst[j] += src[j];
              }
            }
          }
          for (int mi = 0; mi < m_cnt; mi++) {
            int64_t row_c = (filt_zp != 0) ? sum_a_blk[mi] : 0;
            int t_out = m_blk + mi;
            for (int j = 0; j < n_cnt; j++) {
              int oc = n_blk + j;
              int64_t val = acc64 ? acc64[(size_t)mi * bn_stride + j] : (int64_t)acc_blk[(size_t)mi * bn_stride + j];
              int64_t col_c = (int64_t)(bias ? bias[oc] : 0) + (in_zp != 0 ? (int64_t)in_zp * sum_b_panel[j] : 0)
                            + (int64_t)K_tot * in_zp * filt_zp;
              pie_epilogue_store_scalar_u8(val + col_c + row_c, oc, ep, output, ((size_t)b * out_ch + oc) * out_len + t_out);
            }
          }
        }
      }
    }
    return 0;
  }

  int BM = 0, BN = 0, BK = 0;
  if (!pie_choose_tile_dims(out_ch, K_tot, out_len, a_avail, b_avail, acc_avail, acc_elem_bytes, false, &BM, &BN, &BK)) return -1;
  int64_t *acc64 = need_acc64 ? (int64_t *)(acc_raw + (size_t)BM * BN * 4) : NULL;
  PieRequantParams rps_oc[64];
  int64_t sum_w_blk[64], col_const[64];

  if (K_tot <= BK) {
    int k_pad = (K_tot + 15) & ~15, k16 = k_pad >> 4;
    for (int m_blk = 0; m_blk < out_ch; m_blk += BM) {
      int m_cnt = (out_ch - m_blk < BM) ? (out_ch - m_blk) : BM;
      pack_ncl_filter_rows(filter, a_sram, m_blk, m_cnt, 0, K_tot, K_tot, out_ch, filter_oiw);
      for (int mi = 0; mi < m_cnt; mi++) {
        int oc = m_blk + mi;
        if (use_int_rp) rps_oc[mi] = pie_make_requant_params(ep->out_mult[oc], ep->out_shift[oc]);
        sum_w_blk[mi] = (int64_t)(bias ? bias[oc] : 0)
                      + (in_zp != 0 ? (int64_t)in_zp * (int64_t)pie_sum_u8_aligned16(a_sram + (size_t)mi * k_pad, k16) : 0)
                      + (int64_t)K_tot * in_zp * filt_zp;
      }
      for (int b = 0; b < batch; b++) {
        const uint8_t *x_b = input + (size_t)b * in_ch * in_len;
        for (int n_blk = 0; n_blk < out_len; n_blk += BN) {
          int n_cnt = (out_len - n_blk < BN) ? (out_len - n_blk) : BN;
          int n_tiles = (n_cnt + 15) >> 4, bn_stride = n_tiles << 4;
          int acc_stride_bytes = bn_stride * (int)sizeof(uint32_t);
          for (int t = 0; t < n_tiles; t++) {
            int nt = t << 4, n_rem = (n_cnt - nt < 16) ? (n_cnt - nt) : 16;
            uint8_t *b_dst = b_sram + (size_t)t * k_pad * 16;
            pack_ncl_input_tile16(x_b, b_dst, 0, K_tot, n_blk + nt, n_rem, in_len, kernel_size, in_ch,
                                  stride, pad_left, dilation, filter_oiw, pad_byte);
            if (filt_zp != 0) {
              __attribute__((aligned(16))) uint32_t sb16[16];
              pie_sumb16_u8_packed(b_dst, k_pad, sb16);
              for (int j = 0; j < n_rem; j++) col_const[nt + j] = (int64_t)filt_zp * (int64_t)sb16[j];
            } else {
              memset(col_const + nt, 0, (size_t)n_rem * sizeof(int64_t));
            }
            pie_gemm_mblk16_u8_vsmulas(a_sram, b_dst, k16, m_cnt, acc_blk + nt, acc_stride_bytes);
          }
for (int mi = 0; mi < m_cnt; mi++) {
            int oc = m_blk + mi;
            float fsc = use_int_rp ? 0.0f : ep->fscale[oc];
            PieEpilogue ep_oc = *ep;
            if (ep_oc.fbias) ep_oc.fbias += oc;
            pie_epilogue_ncl_row_u8_u32(acc_blk + (size_t)mi * bn_stride, col_const, &rps_oc[mi], fsc,sum_w_blk[mi], n_cnt, &ep_oc, output, ((size_t)b * out_ch + oc) * out_len + n_blk);
          }
        }
      }
    }
  } else {
    for (int b = 0; b < batch; b++) {
      const uint8_t *x_b = input + (size_t)b * in_ch * in_len;
      for (int n_blk = 0; n_blk < out_len; n_blk += BN) {
        int n_cnt = (out_len - n_blk < BN) ? (out_len - n_blk) : BN;
        int n_tiles = (n_cnt + 15) >> 4, bn_stride = n_tiles << 4;
        int acc_stride_bytes = bn_stride * (int)sizeof(uint32_t);
        memset(col_const, 0, (size_t)n_cnt * sizeof(int64_t));

        for (int m_blk = 0; m_blk < out_ch; m_blk += BM) {
          int m_cnt = (out_ch - m_blk < BM) ? (out_ch - m_blk) : BM;
          for (int mi = 0; mi < m_cnt; mi++) {
            int oc = m_blk + mi;
            if (use_int_rp) rps_oc[mi] = pie_make_requant_params(ep->out_mult[oc], ep->out_shift[oc]);
            sum_w_blk[mi] = (int64_t)(bias ? bias[oc] : 0) + (int64_t)K_tot * in_zp * filt_zp;
          }
          if (acc64) memset(acc64, 0, (size_t)m_cnt * bn_stride * sizeof(int64_t));

          for (int k_blk = 0; k_blk < K_tot; k_blk += BK) {
            int k_len = (K_tot - k_blk < BK) ? (K_tot - k_blk) : BK;
            int k_pad = (k_len + 15) & ~15, k16 = k_pad >> 4;
            pack_ncl_filter_rows(filter, a_sram, m_blk, m_cnt, k_blk, k_len, K_tot, out_ch, filter_oiw);
            if (in_zp != 0) {
              for (int mi = 0; mi < m_cnt; mi++) sum_w_blk[mi] += (int64_t)in_zp * (int64_t)pie_sum_u8_aligned16(a_sram + (size_t)mi * k_pad, k16);
            }
            for (int t = 0; t < n_tiles; t++) {
              int nt = t << 4, n_rem = (n_cnt - nt < 16) ? (n_cnt - nt) : 16;
              uint8_t *b_dst = b_sram + (size_t)t * k_pad * 16;
              pack_ncl_input_tile16(x_b, b_dst, k_blk, k_len, n_blk + nt, n_rem, in_len, kernel_size, in_ch,
                                    stride, pad_left, dilation, filter_oiw, pad_byte);
              if (filt_zp != 0 && m_blk == 0) {
                __attribute__((aligned(16))) uint32_t sb16[16];
                pie_sumb16_u8_packed(b_dst, k_pad, sb16);
                for (int j = 0; j < n_rem; j++) col_const[nt + j] += (int64_t)filt_zp * (int64_t)sb16[j];
              }
              if (acc64 || k_blk == 0) pie_gemm_mblk16_u8_vsmulas(a_sram, b_dst, k16, m_cnt, acc_blk + nt, acc_stride_bytes);
              else                     pie_gemm_mblk16_u8_acc_vsmulas(a_sram, b_dst, k16, m_cnt, acc_blk + nt, acc_stride_bytes);
            }
            if (acc64) {
              for (int mi = 0; mi < m_cnt; mi++) {
                const uint32_t *src = acc_blk + (size_t)mi * bn_stride;
                int64_t *dst = acc64 + (size_t)mi * bn_stride;
                for (int j = 0; j < n_cnt; j++) dst[j] += src[j];
              }
            }
          }
          for (int mi = 0; mi < m_cnt; mi++) {
            int oc = m_blk + mi;
            size_t y_off = ((size_t)b * out_ch + oc) * out_len + n_blk;
            if (!acc64) {
              float fsc = use_int_rp ? 0.0f : ep->fscale[oc];
              PieEpilogue ep_oc = *ep;
              if (ep_oc.fbias) ep_oc.fbias += oc;
              pie_epilogue_ncl_row_u8_u32(acc_blk + (size_t)mi * bn_stride, col_const, &rps_oc[mi], fsc,
                                          sum_w_blk[mi], n_cnt, &ep_oc, output, y_off);
            } else {
              const int64_t *row64 = acc64 + (size_t)mi * bn_stride;
              for (int j = 0; j < n_cnt; j++) pie_epilogue_store_scalar_u8(row64[j] + col_const[j] + sum_w_blk[mi], oc, ep, output, y_off + j);
            }
          }
        }
      }
    }
  }
  return 0;
}

/* ============================================================================
 * Core Runners: Depthwise Conv1D NCL S8 & U8
 * ============================================================================ */
static int dw_conv1d_ncl_s8_core(const int8_t *input, const int8_t *filter, const int32_t *bias, void *output,
                                 int batch, int in_ch, int in_len, int depth_mult,
                                 int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                                 int32_t in_zp, int32_t filt_zp, const PieEpilogue *ep,
                                 void *a_scratch, size_t a_scratch_bytes,
                                 void *b_scratch, size_t b_scratch_bytes,
                                 void *acc_scratch, size_t acc_scratch_bytes) {
  if (!input || !filter || !output || !validate_epilogue(ep)) return -1;
  if (batch <= 0 || in_ch <= 0 || in_len <= 0 || depth_mult <= 0 ||
      kernel_size <= 0 || stride <= 0 || pad_left < 0 || pad_right < 0 || dilation <= 0) return -1;
  int eff_k = dilation * (kernel_size - 1) + 1;
  int num = in_len + pad_left + pad_right - eff_k;
  if (num < 0) return -1;
  int out_len = num / stride + 1, out_ch = in_ch * depth_mult;

  uint8_t *a_raw = NULL, *b_raw = NULL, *acc_raw = NULL;
  size_t a_avail = 0, b_avail = 0, acc_avail = 0;
  if (!pie_align_scratch_16(a_scratch, a_scratch_bytes, &a_raw, &a_avail) ||
      !pie_align_scratch_16(b_scratch, b_scratch_bytes, &b_raw, &b_avail) ||
      !pie_align_scratch_16(acc_scratch, acc_scratch_bytes, &acc_raw, &acc_avail)) return -1;
  if (a_avail < 48 || b_avail < 48 || acc_avail < 64) return -1;

  pie_ensure_enabled();
  const bool use_int_rp = (ep->mode == PIE_EPILOGUE_INT ||
                         ep->mode == PIE_EPILOGUE_LUT ||
                         ep->mode == PIE_EPILOGUE_DQ);
  size_t min_ab = (a_avail < b_avail) ? a_avail : b_avail;
  int kw_max = (int)((min_ab - 32u) >> 4);

  if (out_len >= 16 && in_zp >= -127 && in_zp <= 128 && kw_max >= 1 && kernel_size <= kw_max) {
    const int8_t pad_byte = (int8_t)(-in_zp);
    int8_t *x_tile = (int8_t *)a_raw, *w_tile = (int8_t *)b_raw;
    int32_t *acc16 = (int32_t *)acc_raw;
    int t_aligned = out_len & ~15;
    __attribute__((aligned(16))) int32_t sumx16[16];
    int64_t col_const[16];

    for (int b = 0; b < batch; b++) {
      const int8_t *x_b = input + (size_t)b * in_ch * in_len;
      for (int ic = 0; ic < in_ch; ic++) {
        const int8_t *x_ic = x_b + (size_t)ic * in_len;
        for (int dm = 0; dm < depth_mult; dm++) {
          int oc = ic * depth_mult + dm;

          PieEpilogue ep_oc = *ep;
          if (ep_oc.fbias) ep_oc.fbias += oc;

          const int8_t *w_oc = filter + (size_t)oc * kernel_size;
          PieRequantParams rp = use_int_rp ? pie_make_requant_params(ep->out_mult[oc], ep->out_shift[oc]) : (PieRequantParams){0};
          float fsc = use_int_rp ? 0.0f : ep->fscale[oc];
          int32_t sum_w = 0;
          for (int kw = 0; kw < kernel_size; kw++) { memset(w_tile + (size_t)kw * 16, (uint8_t)w_oc[kw], 16); sum_w += w_oc[kw]; }
          int64_t oc_const = (int64_t)(bias ? bias[oc] : 0) + (int64_t)in_zp * sum_w + (int64_t)kernel_size * in_zp * filt_zp;

          for (int t0 = 0; t0 < t_aligned; t0 += 16) {
            for (int kw = 0; kw < kernel_size; kw++) {
              int8_t *d = x_tile + (size_t)kw * 16;
              int t_in0 = t0 * stride - pad_left + kw * dilation;
              if (stride == 1 && t_in0 >= 0 && t_in0 + 16 <= in_len) memcpy(d, x_ic + t_in0, 16);
              else for (int j = 0; j < 16; j++) { int ti = t_in0 + j * stride; d[j] = ((unsigned)ti < (unsigned)in_len) ? x_ic[ti] : pad_byte; }
            }
            pie_dw1d_tile16_s8(x_tile, w_tile, kernel_size, acc16);
            if (filt_zp != 0) {
              pie_sumb16_s8_packed(x_tile, kernel_size, sumx16);
              for (int j = 0; j < 16; j++) col_const[j] = (int64_t)filt_zp * sumx16[j];
            } else {
              memset(col_const, 0, sizeof(col_const));
            }
            pie_epilogue_ncl_row_s8_i32(acc16, col_const, &rp, fsc, oc_const, 16, &ep_oc, output, ((size_t)b * out_ch + oc) * out_len + t0);
          }
          for (int t = t_aligned; t < out_len; t++) {
            int64_t acc = bias ? bias[oc] : 0;
            for (int kw = 0; kw < kernel_size; kw++) {
              int ti = t * stride - pad_left + kw * dilation;
              if ((unsigned)ti < (unsigned)in_len) acc += (int64_t)(x_ic[ti] + in_zp) * (int64_t)(w_oc[kw] + filt_zp);
            }
            pie_epilogue_store_scalar_s8(acc, oc, ep, output, ((size_t)b * out_ch + oc) * out_len + t);
          }
        }
      }
    }
    return 0;
  }

  for (int b = 0; b < batch; b++) {
    const int8_t *x_b = input + (size_t)b * in_ch * in_len;
    for (int ic = 0; ic < in_ch; ic++) {
      const int8_t *x_ic = x_b + (size_t)ic * in_len;
      for (int dm = 0; dm < depth_mult; dm++) {
        int oc = ic * depth_mult + dm;
        const int8_t *w_oc = filter + (size_t)oc * kernel_size;
        for (int t = 0; t < out_len; t++) {
          int64_t acc = bias ? bias[oc] : 0;
          for (int kw = 0; kw < kernel_size; kw++) {
            int ti = t * stride - pad_left + kw * dilation;
            if ((unsigned)ti < (unsigned)in_len) acc += (int64_t)(x_ic[ti] + in_zp) * (int64_t)(w_oc[kw] + filt_zp);
          }
          pie_epilogue_store_scalar_s8(acc, oc, ep, output, ((size_t)b * out_ch + oc) * out_len + t);
        }
      }
    }
  }
  return 0;
}

static int dw_conv1d_ncl_u8_core(const uint8_t *input, const uint8_t *filter, const int32_t *bias, void *output,
                                 int batch, int in_ch, int in_len, int depth_mult,
                                 int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                                 int32_t in_zp, int32_t filt_zp, const PieEpilogue *ep,
                                 void *a_scratch, size_t a_scratch_bytes,
                                 void *b_scratch, size_t b_scratch_bytes,
                                 void *acc_scratch, size_t acc_scratch_bytes) {
  if (!input || !filter || !output || !validate_epilogue(ep)) return -1;
  if (batch <= 0 || in_ch <= 0 || in_len <= 0 || depth_mult <= 0 ||
      kernel_size <= 0 || stride <= 0 || pad_left < 0 || pad_right < 0 || dilation <= 0) return -1;
  int eff_k = dilation * (kernel_size - 1) + 1;
  int num = in_len + pad_left + pad_right - eff_k;
  if (num < 0) return -1;
  int out_len = num / stride + 1, out_ch = in_ch * depth_mult;

  uint8_t *a_raw = NULL, *b_raw = NULL, *acc_raw = NULL;
  size_t a_avail = 0, b_avail = 0, acc_avail = 0;
  if (!pie_align_scratch_16(a_scratch, a_scratch_bytes, &a_raw, &a_avail) ||
      !pie_align_scratch_16(b_scratch, b_scratch_bytes, &b_raw, &b_avail) ||
      !pie_align_scratch_16(acc_scratch, acc_scratch_bytes, &acc_raw, &acc_avail)) return -1;
  if (a_avail < 48 || b_avail < 48 || acc_avail < 64) return -1;

  pie_ensure_enabled();
  const bool use_int_rp = (ep->mode == PIE_EPILOGUE_INT ||
                         ep->mode == PIE_EPILOGUE_LUT ||
                         ep->mode == PIE_EPILOGUE_DQ);
  size_t min_ab = (a_avail < b_avail) ? a_avail : b_avail;
  int kw_max = (int)((min_ab - 32u) >> 4);

  if (out_len >= 16 && in_zp >= -255 && in_zp <= 0 && kw_max >= 1 && kernel_size <= kw_max) {
    const uint8_t pad_byte = (uint8_t)(-in_zp);
    uint8_t *x_tile = a_raw, *w_tile = b_raw;
    uint32_t *acc16 = (uint32_t *)acc_raw;
    int t_aligned = out_len & ~15;
    __attribute__((aligned(16))) uint32_t sumx16[16];
    int64_t col_const[16];

    for (int b = 0; b < batch; b++) {
      const uint8_t *x_b = input + (size_t)b * in_ch * in_len;
      for (int ic = 0; ic < in_ch; ic++) {
        const uint8_t *x_ic = x_b + (size_t)ic * in_len;
        for (int dm = 0; dm < depth_mult; dm++) {
          int oc = ic * depth_mult + dm;
          PieEpilogue ep_oc = *ep;
          if (ep_oc.fbias) ep_oc.fbias += oc;
          const uint8_t *w_oc = filter + (size_t)oc * kernel_size;
          PieRequantParams rp = use_int_rp ? pie_make_requant_params(ep->out_mult[oc], ep->out_shift[oc]) : (PieRequantParams){0};
          float fsc = use_int_rp ? 0.0f : ep->fscale[oc];
          uint32_t sum_w = 0;
          for (int kw = 0; kw < kernel_size; kw++) { memset(w_tile + (size_t)kw * 16, w_oc[kw], 16); sum_w += w_oc[kw]; }
          int64_t oc_const = (int64_t)(bias ? bias[oc] : 0) + (int64_t)in_zp * (int64_t)sum_w + (int64_t)kernel_size * in_zp * filt_zp;

          for (int t0 = 0; t0 < t_aligned; t0 += 16) {
            for (int kw = 0; kw < kernel_size; kw++) {
              uint8_t *d = x_tile + (size_t)kw * 16;
              int t_in0 = t0 * stride - pad_left + kw * dilation;
              if (stride == 1 && t_in0 >= 0 && t_in0 + 16 <= in_len) memcpy(d, x_ic + t_in0, 16);
              else for (int j = 0; j < 16; j++) { int ti = t_in0 + j * stride; d[j] = ((unsigned)ti < (unsigned)in_len) ? x_ic[ti] : pad_byte; }
            }
            pie_dw1d_tile16_u8(x_tile, w_tile, kernel_size, acc16);
            if (filt_zp != 0) {
              pie_sumb16_u8_packed(x_tile, kernel_size, sumx16);
              for (int j = 0; j < 16; j++) col_const[j] = (int64_t)filt_zp * (int64_t)sumx16[j];
            } else {
              memset(col_const, 0, sizeof(col_const));
            }
            pie_epilogue_ncl_row_u8_u32(acc16, col_const, &rp, fsc, oc_const, 16, &ep_oc, output, ((size_t)b * out_ch + oc) * out_len + t0);
          }
          for (int t = t_aligned; t < out_len; t++) {
            int64_t acc = bias ? bias[oc] : 0;
            for (int kw = 0; kw < kernel_size; kw++) {
              int ti = t * stride - pad_left + kw * dilation;
              if ((unsigned)ti < (unsigned)in_len) acc += (int64_t)((int32_t)x_ic[ti] + in_zp) * (int64_t)(w_oc[kw] + filt_zp);
            }
            pie_epilogue_store_scalar_u8(acc, oc, ep, output, ((size_t)b * out_ch + oc) * out_len + t);
          }
        }
      }
    }
    return 0;
  }

  for (int b = 0; b < batch; b++) {
    const uint8_t *x_b = input + (size_t)b * in_ch * in_len;
    for (int ic = 0; ic < in_ch; ic++) {
      const uint8_t *x_ic = x_b + (size_t)ic * in_len;
      for (int dm = 0; dm < depth_mult; dm++) {
        int oc = ic * depth_mult + dm;
        const uint8_t *w_oc = filter + (size_t)oc * kernel_size;
        for (int t = 0; t < out_len; t++) {
          int64_t acc = bias ? bias[oc] : 0;
          for (int kw = 0; kw < kernel_size; kw++) {
            int ti = t * stride - pad_left + kw * dilation;
            if ((unsigned)ti < (unsigned)in_len) acc += (int64_t)((int32_t)x_ic[ti] + in_zp) * (int64_t)(w_oc[kw] + filt_zp);
          }
          pie_epilogue_store_scalar_u8(acc, oc, ep, output, ((size_t)b * out_ch + oc) * out_len + t);
        }
      }
    }
  }
  return 0;
}

/* ============================================================================
 * Thin Public Wrappers (Conv1D NCL + Depthwise NCL, All 6 Modes, S8 & U8)
 * ============================================================================ */
int conv1d_ncl_s8_simd(const int8_t *i, const int8_t *f, const int32_t *bi, int8_t *o, int B, int C, int L, int OC, int K, int S, int pL, int pR, int D, bool oiw, int32_t iz, int32_t fz, const int32_t *m, const int32_t *sh, int32_t oz, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx) {
  PieEpilogue ep = {PIE_EPILOGUE_INT, m, sh, NULL, NULL, 0.0f, oz, mn, mx};
  return conv1d_ncl_s8_core(i, f, bi, o, B, C, L, OC, K, S, pL, pR, D, oiw, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int conv1d_ncl_u8_simd(const uint8_t *i, const uint8_t *f, const int32_t *bi, uint8_t *o, int B, int C, int L, int OC, int K, int S, int pL, int pR, int D, bool oiw, int32_t iz, int32_t fz, const int32_t *m, const int32_t *sh, int32_t oz, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx) {
  PieEpilogue ep = {PIE_EPILOGUE_INT, m, sh, NULL, NULL, 0.0f, oz, mn, mx};
  return conv1d_ncl_u8_core(i, f, bi, o, B, C, L, OC, K, S, pL, pR, D, oiw, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}

int conv1d_ncl_s8_lut_simd(const int8_t *i, const int8_t *f, const int32_t *bi, int8_t *o, int B, int C, int L, int OC, int K, int S, int pL, int pR, int D, bool oiw, int32_t iz, int32_t fz, const int32_t *m, const int32_t *sh, const int8_t *lut, int32_t oz, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx) {
  PieEpilogue ep = {PIE_EPILOGUE_LUT, m, sh, NULL, lut, 0.0f, oz, mn, mx};
  return conv1d_ncl_s8_core(i, f, bi, o, B, C, L, OC, K, S, pL, pR, D, oiw, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int conv1d_ncl_u8_lut_simd(const uint8_t *i, const uint8_t *f, const int32_t *bi, uint8_t *o, int B, int C, int L, int OC, int K, int S, int pL, int pR, int D, bool oiw, int32_t iz, int32_t fz, const int32_t *m, const int32_t *sh, const uint8_t *lut, int32_t oz, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx) {
  PieEpilogue ep = {PIE_EPILOGUE_LUT, m, sh, NULL, lut, 0.0f, oz, mn, mx};
  return conv1d_ncl_u8_core(i, f, bi, o, B, C, L, OC, K, S, pL, pR, D, oiw, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int conv1d_ncl_s8_flut_simd(const int8_t *i, const int8_t *f, const int32_t *bi, int8_t *o, int B, int C, int L, int OC, int K, int S, int pL, int pR, int D, bool oiw, int32_t iz, int32_t fz, const float *sc, const int8_t *lut, int32_t oz, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx) {
  PieEpilogue ep = {PIE_EPILOGUE_FLUT, NULL, NULL, sc, lut, 0.0f, oz, mn, mx};
  return conv1d_ncl_s8_core(i, f, bi, o, B, C, L, OC, K, S, pL, pR, D, oiw, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int conv1d_ncl_u8_flut_simd(const uint8_t *i, const uint8_t *f, const int32_t *bi, uint8_t *o, int B, int C, int L, int OC, int K, int S, int pL, int pR, int D, bool oiw, int32_t iz, int32_t fz, const float *sc, const uint8_t *lut, int32_t oz, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx) {
  PieEpilogue ep = {PIE_EPILOGUE_FLUT, NULL, NULL, sc, lut, 0.0f, oz, mn, mx};
  return conv1d_ncl_u8_core(i, f, bi, o, B, C, L, OC, K, S, pL, pR, D, oiw, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}


int conv1d_ncl_s8_fscale_simd(const int8_t *i, const int8_t *f, const int32_t *bi, int8_t *o, int B, int C, int L, int OC, int K, int S, int pL, int pR, int D, bool oiw, int32_t iz, int32_t fz, const float *sc, int32_t oz, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx) {
  PieEpilogue ep = {PIE_EPILOGUE_FSCALE, NULL, NULL, sc, NULL, 0.0f, oz, mn, mx};
  return conv1d_ncl_s8_core(i, f, bi, o, B, C, L, OC, K, S, pL, pR, D, oiw, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int conv1d_ncl_u8_fscale_simd(const uint8_t *i, const uint8_t *f, const int32_t *bi, uint8_t *o, int B, int C, int L, int OC, int K, int S, int pL, int pR, int D, bool oiw, int32_t iz, int32_t fz, const float *sc, int32_t oz, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx) {
  PieEpilogue ep = {PIE_EPILOGUE_FSCALE, NULL, NULL, sc, NULL, 0.0f, oz, mn, mx};
  return conv1d_ncl_u8_core(i, f, bi, o, B, C, L, OC, K, S, pL, pR, D, oiw, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int conv1d_ncl_s8_f32_simd(const int8_t *i, const int8_t *f, const int32_t *bi, float *o, int B, int C, int L, int OC, int K, int S, int pL, int pR, int D, bool oiw, int32_t iz, int32_t fz, const float *sc, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb) {
  PieEpilogue ep = {PIE_EPILOGUE_F32, NULL, NULL, sc, NULL, 0.0f, 0, 0, 0};
  return conv1d_ncl_s8_core(i, f, bi, o, B, C, L, OC, K, S, pL, pR, D, oiw, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int conv1d_ncl_u8_f32_simd(const uint8_t *i, const uint8_t *f, const int32_t *bi, float *o, int B, int C, int L, int OC, int K, int S, int pL, int pR, int D, bool oiw, int32_t iz, int32_t fz, const float *sc, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb) {
  PieEpilogue ep = {PIE_EPILOGUE_F32, NULL, NULL, sc, NULL, 0.0f, 0, 0, 0};
  return conv1d_ncl_u8_core(i, f, bi, o, B, C, L, OC, K, S, pL, pR, D, oiw, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int conv1d_ncl_s8_dq_simd(const int8_t *i, const int8_t *f, const int32_t *bi, float *o, int B, int C, int L, int OC, int K, int S, int pL, int pR, int D, bool oiw, int32_t iz, int32_t fz, const int32_t *m, const int32_t *sh, int32_t oz, float ys, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx) {
  PieEpilogue ep = {PIE_EPILOGUE_DQ, m, sh, NULL, NULL, ys, oz, mn, mx};
  return conv1d_ncl_s8_core(i, f, bi, o, B, C, L, OC, K, S, pL, pR, D, oiw, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int conv1d_ncl_u8_dq_simd(const uint8_t *i, const uint8_t *f, const int32_t *bi, float *o, int B, int C, int L, int OC, int K, int S, int pL, int pR, int D, bool oiw, int32_t iz, int32_t fz, const int32_t *m, const int32_t *sh, int32_t oz, float ys, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx) {
  PieEpilogue ep = {PIE_EPILOGUE_DQ, m, sh, NULL, NULL, ys, oz, mn, mx};
  return conv1d_ncl_u8_core(i, f, bi, o, B, C, L, OC, K, S, pL, pR, D, oiw, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int conv1d_ncl_s8_fscale_dq_simd(const int8_t *i, const int8_t *f, const int32_t *bi, float *o, int B, int C, int L, int OC, int K, int S, int pL, int pR, int D, bool oiw, int32_t iz, int32_t fz, const float *sc, int32_t oz, float ys, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx) {
  PieEpilogue ep = {PIE_EPILOGUE_FSCALE_DQ, NULL, NULL, sc, NULL, ys, oz, mn, mx};
  return conv1d_ncl_s8_core(i, f, bi, o, B, C, L, OC, K, S, pL, pR, D, oiw, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int conv1d_ncl_u8_fscale_dq_simd(const uint8_t *i, const uint8_t *f, const int32_t *bi, float *o, int B, int C, int L, int OC, int K, int S, int pL, int pR, int D, bool oiw, int32_t iz, int32_t fz, const float *sc, int32_t oz, float ys, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx) {
  PieEpilogue ep = {PIE_EPILOGUE_FSCALE_DQ, NULL, NULL, sc, NULL, ys, oz, mn, mx};
  return conv1d_ncl_u8_core(i, f, bi, o, B, C, L, OC, K, S, pL, pR, D, oiw, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}

int depthwise_conv1d_ncl_s8_simd(const int8_t *i, const int8_t *f, const int32_t *bi, int8_t *o, int B, int C, int L, int dm, int K, int S, int pL, int pR, int D, int32_t iz, int32_t fz, const int32_t *m, const int32_t *sh, int32_t oz, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx) {
  PieEpilogue ep = {PIE_EPILOGUE_INT, m, sh, NULL, NULL, 0.0f, oz, mn, mx};
  return dw_conv1d_ncl_s8_core(i, f, bi, o, B, C, L, dm, K, S, pL, pR, D, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int depthwise_conv1d_ncl_u8_simd(const uint8_t *i, const uint8_t *f, const int32_t *bi, uint8_t *o, int B, int C, int L, int dm, int K, int S, int pL, int pR, int D, int32_t iz, int32_t fz, const int32_t *m, const int32_t *sh, int32_t oz, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx) {
  PieEpilogue ep = {PIE_EPILOGUE_INT, m, sh, NULL, NULL, 0.0f, oz, mn, mx};
  return dw_conv1d_ncl_u8_core(i, f, bi, o, B, C, L, dm, K, S, pL, pR, D, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}


int depthwise_conv1d_ncl_s8_lut_simd(const int8_t *i, const int8_t *f, const int32_t *bi, int8_t *o, int B, int C, int L, int dm, int K, int S, int pL, int pR, int D, int32_t iz, int32_t fz, const int32_t *m, const int32_t *sh, const int8_t *lut, int32_t oz, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx) {
  PieEpilogue ep = {PIE_EPILOGUE_LUT, m, sh, NULL, lut, 0.0f, oz, mn, mx};
  return dw_conv1d_ncl_s8_core(i, f, bi, o, B, C, L, dm, K, S, pL, pR, D, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int depthwise_conv1d_ncl_u8_lut_simd(const uint8_t *i, const uint8_t *f, const int32_t *bi, uint8_t *o, int B, int C, int L, int dm, int K, int S, int pL, int pR, int D, int32_t iz, int32_t fz, const int32_t *m, const int32_t *sh, const uint8_t *lut, int32_t oz, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx) {
  PieEpilogue ep = {PIE_EPILOGUE_LUT, m, sh, NULL, lut, 0.0f, oz, mn, mx};
  return dw_conv1d_ncl_u8_core(i, f, bi, o, B, C, L, dm, K, S, pL, pR, D, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int depthwise_conv1d_ncl_s8_flut_simd(const int8_t *i, const int8_t *f, const int32_t *bi, int8_t *o, int B, int C, int L, int dm, int K, int S, int pL, int pR, int D, int32_t iz, int32_t fz, const float *sc, const int8_t *lut, int32_t oz, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx) {
  PieEpilogue ep = {PIE_EPILOGUE_FLUT, NULL, NULL, sc, lut, 0.0f, oz, mn, mx};
  return dw_conv1d_ncl_s8_core(i, f, bi, o, B, C, L, dm, K, S, pL, pR, D, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int depthwise_conv1d_ncl_u8_flut_simd(const uint8_t *i, const uint8_t *f, const int32_t *bi, uint8_t *o, int B, int C, int L, int dm, int K, int S, int pL, int pR, int D, int32_t iz, int32_t fz, const float *sc, const uint8_t *lut, int32_t oz, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx) {
  PieEpilogue ep = {PIE_EPILOGUE_FLUT, NULL, NULL, sc, lut, 0.0f, oz, mn, mx};
  return dw_conv1d_ncl_u8_core(i, f, bi, o, B, C, L, dm, K, S, pL, pR, D, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}


int depthwise_conv1d_ncl_s8_fscale_simd(const int8_t *i, const int8_t *f, const int32_t *bi, int8_t *o, int B, int C, int L, int dm, int K, int S, int pL, int pR, int D, int32_t iz, int32_t fz, const float *sc, int32_t oz, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx) {
  PieEpilogue ep = {PIE_EPILOGUE_FSCALE, NULL, NULL, sc, NULL, 0.0f, oz, mn, mx};
  return dw_conv1d_ncl_s8_core(i, f, bi, o, B, C, L, dm, K, S, pL, pR, D, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int depthwise_conv1d_ncl_u8_fscale_simd(const uint8_t *i, const uint8_t *f, const int32_t *bi, uint8_t *o, int B, int C, int L, int dm, int K, int S, int pL, int pR, int D, int32_t iz, int32_t fz, const float *sc, int32_t oz, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx) {
  PieEpilogue ep = {PIE_EPILOGUE_FSCALE, NULL, NULL, sc, NULL, 0.0f, oz, mn, mx};
  return dw_conv1d_ncl_u8_core(i, f, bi, o, B, C, L, dm, K, S, pL, pR, D, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int depthwise_conv1d_ncl_s8_f32_simd(const int8_t *i, const int8_t *f, const int32_t *bi, float *o, int B, int C, int L, int dm, int K, int S, int pL, int pR, int D, int32_t iz, int32_t fz, const float *sc, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb) {
  PieEpilogue ep = {PIE_EPILOGUE_F32, NULL, NULL, sc, NULL, 0.0f, 0, 0, 0};
  return dw_conv1d_ncl_s8_core(i, f, bi, o, B, C, L, dm, K, S, pL, pR, D, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int depthwise_conv1d_ncl_u8_f32_simd(const uint8_t *i, const uint8_t *f, const int32_t *bi, float *o, int B, int C, int L, int dm, int K, int S, int pL, int pR, int D, int32_t iz, int32_t fz, const float *sc, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb) {
  PieEpilogue ep = {PIE_EPILOGUE_F32, NULL, NULL, sc, NULL, 0.0f, 0, 0, 0};
  return dw_conv1d_ncl_u8_core(i, f, bi, o, B, C, L, dm, K, S, pL, pR, D, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int depthwise_conv1d_ncl_s8_dq_simd(const int8_t *i, const int8_t *f, const int32_t *bi, float *o, int B, int C, int L, int dm, int K, int S, int pL, int pR, int D, int32_t iz, int32_t fz, const int32_t *m, const int32_t *sh, int32_t oz, float ys, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx) {
  PieEpilogue ep = {PIE_EPILOGUE_DQ, m, sh, NULL, NULL, ys, oz, mn, mx};
  return dw_conv1d_ncl_s8_core(i, f, bi, o, B, C, L, dm, K, S, pL, pR, D, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int depthwise_conv1d_ncl_u8_dq_simd(const uint8_t *i, const uint8_t *f, const int32_t *bi, float *o, int B, int C, int L, int dm, int K, int S, int pL, int pR, int D, int32_t iz, int32_t fz, const int32_t *m, const int32_t *sh, int32_t oz, float ys, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx) {
  PieEpilogue ep = {PIE_EPILOGUE_DQ, m, sh, NULL, NULL, ys, oz, mn, mx};
  return dw_conv1d_ncl_u8_core(i, f, bi, o, B, C, L, dm, K, S, pL, pR, D, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int depthwise_conv1d_ncl_s8_fscale_dq_simd(const int8_t *i, const int8_t *f, const int32_t *bi, float *o, int B, int C, int L, int dm, int K, int S, int pL, int pR, int D, int32_t iz, int32_t fz, const float *sc, int32_t oz, float ys, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx) {
  PieEpilogue ep = {PIE_EPILOGUE_FSCALE_DQ, NULL, NULL, sc, NULL, ys, oz, mn, mx};
  return dw_conv1d_ncl_s8_core(i, f, bi, o, B, C, L, dm, K, S, pL, pR, D, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int depthwise_conv1d_ncl_u8_fscale_dq_simd(const uint8_t *i, const uint8_t *f, const int32_t *bi, float *o, int B, int C, int L, int dm, int K, int S, int pL, int pR, int D, int32_t iz, int32_t fz, const float *sc, int32_t oz, float ys, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx) {
  PieEpilogue ep = {PIE_EPILOGUE_FSCALE_DQ, NULL, NULL, sc, NULL, ys, oz, mn, mx};
  return dw_conv1d_ncl_u8_core(i, f, bi, o, B, C, L, dm, K, S, pL, pR, D, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}






/* ============================================================================
 * S16 (8-Lane) Helpers, Cores & Public Wrappers (Conv1D NCL + Depthwise NCL)
 * ============================================================================ */
static inline void fill_ncl_s16(int16_t *dst, int16_t val, int count) {
  if (val == 0) memset(dst, 0, (size_t)count * sizeof(int16_t));
  else          for (int i = 0; i < count; i++) dst[i] = val;
}

static void pack_ncl_input_tile8_s16(const int16_t *x_b, int16_t *b_dst,
                                     int k_blk, int k_len, int t_start, int t_cnt,
                                     int in_len, int kernel_size, int in_ch,
                                     int stride, int pad_left, int dilation,
                                     bool filter_oiw, int16_t pad_val) {
  int k_pad = (k_len + 7) & ~7, rem = k_len, kk = 0;
  if (filter_oiw) {
    int ic = k_blk / kernel_size, kw = k_blk % kernel_size;
    while (rem > 0) {
      int kw_end = (kw + rem < kernel_size) ? (kw + rem) : kernel_size;
      const int16_t *x_ic = x_b + (size_t)ic * in_len;
      for (; kw < kw_end; kw++, kk++, rem--) {
        int16_t *d = b_dst + (size_t)kk * 8;
        int t_in0 = t_start * stride - pad_left + kw * dilation;
        if (stride == 1 && t_in0 >= 0 && t_in0 + t_cnt <= in_len) {
          memcpy(d, x_ic + t_in0, (size_t)t_cnt * sizeof(int16_t));
        } else {
          for (int j = 0; j < t_cnt; j++) {
            int ti = t_in0 + j * stride;
            d[j] = ((unsigned)ti < (unsigned)in_len) ? x_ic[ti] : pad_val;
          }
        }
        if (t_cnt < 8) memset(d + t_cnt, 0, (size_t)(8 - t_cnt) * sizeof(int16_t));
      }
      ic++; kw = 0;
    }
  } else {
    int kw = k_blk / in_ch, ic = k_blk % in_ch;
    while (rem > 0) {
      int ic_end = (ic + rem < in_ch) ? (ic + rem) : in_ch;
      int t_in0 = t_start * stride - pad_left + kw * dilation;
      for (; ic < ic_end; ic++, kk++, rem--) {
        const int16_t *x_ic = x_b + (size_t)ic * in_len;
        int16_t *d = b_dst + (size_t)kk * 8;
        if (stride == 1 && t_in0 >= 0 && t_in0 + t_cnt <= in_len) {
          memcpy(d, x_ic + t_in0, (size_t)t_cnt * sizeof(int16_t));
        } else {
          for (int j = 0; j < t_cnt; j++) {
            int ti = t_in0 + j * stride;
            d[j] = ((unsigned)ti < (unsigned)in_len) ? x_ic[ti] : pad_val;
          }
        }
        if (t_cnt < 8) memset(d + t_cnt, 0, (size_t)(8 - t_cnt) * sizeof(int16_t));
      }
      kw++; ic = 0;
    }
  }
  if (k_pad > k_len) memset(b_dst + (size_t)k_len * 8, 0, (size_t)(k_pad - k_len) * 8 * sizeof(int16_t));
}

static void pack_ncl_filter_rows_s16(const int16_t *W, int16_t *a_sram,
                                     int oc_blk, int m_cnt, int k_blk, int k_len,
                                     int K_tot, int out_ch, bool filter_oiw) {
  int k_pad = (k_len + 7) & ~7;
  for (int mi = 0; mi < m_cnt; mi++) {
    int16_t *ad = a_sram + (size_t)mi * k_pad;
    if (filter_oiw) {
      memcpy(ad, W + (size_t)(oc_blk + mi) * K_tot + k_blk, (size_t)k_len * sizeof(int16_t));
    } else {
      const int16_t *ws = W + (size_t)k_blk * out_ch + (oc_blk + mi);
      for (int kk = 0; kk < k_len; kk++) ad[kk] = ws[(size_t)kk * out_ch];
    }
    if (k_pad > k_len) memset(ad + k_len, 0, (size_t)(k_pad - k_len) * sizeof(int16_t));
  }
}

static void pack_ncl_as_nlc_row_s16(const int16_t *x_b, int16_t *ad,
                                    int t_out, int k_blk, int k_len, int in_len,
                                    int kernel_size, int in_ch, int stride, int pad_left,
                                    int dilation, bool filter_oiw, int16_t pad_val, int k_pad) {
  int rem = k_len, kk = 0;
  if (filter_oiw) {
    int ic = k_blk / kernel_size, kw = k_blk % kernel_size;
    while (rem > 0) {
      int kw_end = (kw + rem < kernel_size) ? (kw + rem) : kernel_size;
      const int16_t *x_ic = x_b + (size_t)ic * in_len;
      for (; kw < kw_end; kw++, kk++, rem--) {
        int ti = t_out * stride - pad_left + kw * dilation;
        ad[kk] = ((unsigned)ti < (unsigned)in_len) ? x_ic[ti] : pad_val;
      }
      ic++; kw = 0;
    }
  } else {
    int kw = k_blk / in_ch, ic = k_blk % in_ch;
    while (rem > 0) {
      int ic_end = (ic + rem < in_ch) ? (ic + rem) : in_ch;
      int ti = t_out * stride - pad_left + kw * dilation;
      if ((unsigned)ti < (unsigned)in_len) {
        for (; ic < ic_end; ic++, kk++, rem--) ad[kk] = x_b[(size_t)ic * in_len + ti];
      } else {
        int take = ic_end - ic;
        fill_ncl_s16(ad + kk, pad_val, take);
        kk += take; rem -= take;
      }
      kw++; ic = 0;
    }
  }
  if (k_pad > k_len) memset(ad + k_len, 0, (size_t)(k_pad - k_len) * sizeof(int16_t));
}

static void pack_filter_tile8_oc_s16(const int16_t *W, int16_t *w_dst,
                                     int k_blk, int k_len, int oc_start, int oc_cnt,
                                     int K_tot, int out_ch, bool filter_oiw) {
  int k_pad = (k_len + 7) & ~7;
  if (!filter_oiw) {
    const int16_t *w_src = W + (size_t)k_blk * out_ch + oc_start;
    for (int kk = 0; kk < k_len; kk++) {
      int16_t *d = w_dst + (size_t)kk * 8;
      memcpy(d, w_src + (size_t)kk * out_ch, (size_t)oc_cnt * sizeof(int16_t));
      if (oc_cnt < 8) memset(d + oc_cnt, 0, (size_t)(8 - oc_cnt) * sizeof(int16_t));
    }
  } else {
    int k8 = k_len & ~7;
    if (oc_cnt == 8) {
      for (int g = 0; g < 8; g += 4) {
        const int16_t *r0 = W + (size_t)(oc_start + g + 0) * K_tot + k_blk;
        const int16_t *r1 = W + (size_t)(oc_start + g + 1) * K_tot + k_blk;
        const int16_t *r2 = W + (size_t)(oc_start + g + 2) * K_tot + k_blk;
        const int16_t *r3 = W + (size_t)(oc_start + g + 3) * K_tot + k_blk;
        for (int kk = 0; kk < k8; kk += 8) {
          pie_transpose_4x8_s16(r0 + kk, r1 + kk, r2 + kk, r3 + kk, w_dst + (size_t)kk * 8 + g);
        }
      }
      for (int kk = k8; kk < k_len; kk++) {
        int16_t *d = w_dst + (size_t)kk * 8;
        for (int g = 0; g < 8; g++) d[g] = W[(size_t)(oc_start + g) * K_tot + k_blk + kk];
      }
    } else {
      for (int kk = 0; kk < k_len; kk++) {
        int16_t *d = w_dst + (size_t)kk * 8;
        for (int g = 0; g < oc_cnt; g++) d[g] = W[(size_t)(oc_start + g) * K_tot + k_blk + kk];
        memset(d + oc_cnt, 0, (size_t)(8 - oc_cnt) * sizeof(int16_t));
      }
    }
  }
  if (k_pad > k_len) memset(w_dst + (size_t)k_len * 8, 0, (size_t)(k_pad - k_len) * 8 * sizeof(int16_t));
}

static int conv1d_ncl_s16_core(const int16_t *input, const int16_t *filter, const int64_t *bias, void *output,
                               int batch, int in_ch, int in_len, int out_ch,
                               int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                               bool filter_oiw, int32_t in_zp, int32_t filt_zp, const PieEpilogue *ep,
                               void *a_scratch, size_t a_scratch_bytes,
                               void *b_scratch, size_t b_scratch_bytes,
                               void *acc_scratch, size_t acc_scratch_bytes) {
  if (!input || !filter || !output || !validate_epilogue(ep)) return -1;
  if (batch <= 0 || in_ch <= 0 || in_len <= 0 || out_ch <= 0 ||
      kernel_size <= 0 || stride <= 0 || pad_left < 0 || pad_right < 0 || dilation <= 0) return -1;
  int eff_k = dilation * (kernel_size - 1) + 1;
  int num = in_len + pad_left + pad_right - eff_k;
  if (num < 0) return -1;
  int out_len = num / stride + 1;

  uint8_t *a_raw = NULL, *b_raw = NULL, *acc_raw = NULL;
  size_t a_avail = 0, b_avail = 0, acc_avail = 0;
  if (!pie_align_scratch_16(a_scratch, a_scratch_bytes, &a_raw, &a_avail) ||
      !pie_align_scratch_16(b_scratch, b_scratch_bytes, &b_raw, &b_avail) ||
      !pie_align_scratch_16(acc_scratch, acc_scratch_bytes, &acc_raw, &acc_avail)) return -1;
  if (a_avail < 48 || b_avail < 160 || acc_avail < 64) return -1;

  pie_ensure_enabled();
  const int K_tot = in_ch * kernel_size;

  if (in_zp < -32767 || in_zp > 32768) {
    for (int b = 0; b < batch; b++) {
      const int16_t *x_b = input + (size_t)b * in_ch * in_len;
      for (int oc = 0; oc < out_ch; oc++) {
        for (int t = 0; t < out_len; t++) {
          int64_t acc = bias ? bias[oc] : 0;
          for (int ic = 0; ic < in_ch; ic++) {
            for (int kw = 0; kw < kernel_size; kw++) {
              int ti = t * stride - pad_left + kw * dilation;
              if ((unsigned)ti < (unsigned)in_len) {
                int32_t wv = filter_oiw ? filter[(size_t)oc * K_tot + (size_t)ic * kernel_size + kw]
                                        : filter[((size_t)kw * in_ch + ic) * out_ch + oc];
                acc += (int64_t)(x_b[(size_t)ic * in_len + ti] + in_zp) * (int64_t)(wv + filt_zp);
              }
            }
          }
          pie_epilogue_store_scalar_s16(acc, oc, ep, output, ((size_t)b * out_ch + oc) * out_len + t);
        }
      }
    }
    return 0;
  }

  const int16_t pad_val = (int16_t)(-in_zp);
  const bool use_int_rp = (ep->mode == PIE_EPILOGUE_INT || ep->mode == PIE_EPILOGUE_LUT || ep->mode == PIE_EPILOGUE_DQ);
  int16_t *a_sram  = (int16_t *)a_raw;
  int16_t *b_sram  = (int16_t *)b_raw;
  int64_t *acc_blk = (int64_t *)acc_raw;

  /* Regime B: out_len < 8 && out_ch >= 8 */
  if (out_len < 8 && out_ch >= 8) {
    int BM = 0, BN = 0, BK = 0;
    if (!pie_choose_tile_dims_s16(out_len, K_tot, out_ch, a_avail, b_avail, acc_avail, false, &BM, &BN, &BK)) return -1;
    int64_t sum_b_panel[64], sum_a_blk[64];

    for (int n_blk = 0; n_blk < out_ch; n_blk += BN) {
      int n_cnt = (out_ch - n_blk < BN) ? (out_ch - n_blk) : BN;
      int n_tiles = (n_cnt + 7) >> 3, bn_stride = n_tiles << 3;
      int acc_stride_bytes = bn_stride * (int)sizeof(int64_t);
      if (in_zp != 0) memset(sum_b_panel, 0, (size_t)n_cnt * sizeof(int64_t));

      for (int b = 0; b < batch; b++) {
        const int16_t *x_b = input + (size_t)b * in_ch * in_len;
        for (int m_blk = 0; m_blk < out_len; m_blk += BM) {
          int m_cnt = (out_len - m_blk < BM) ? (out_len - m_blk) : BM;
          if (filt_zp != 0) memset(sum_a_blk, 0, (size_t)m_cnt * sizeof(int64_t));

          for (int k_blk = 0; k_blk < K_tot; k_blk += BK) {
            int k_len = (K_tot - k_blk < BK) ? (K_tot - k_blk) : BK;
            int k_pad = (k_len + 7) & ~7, k8 = k_pad >> 3;
            for (int mi = 0; mi < m_cnt; mi++) {
              int16_t *ad = a_sram + (size_t)mi * k_pad;
              pack_ncl_as_nlc_row_s16(x_b, ad, m_blk + mi, k_blk, k_len, in_len,
                                      kernel_size, in_ch, stride, pad_left, dilation, filter_oiw, pad_val, k_pad);
              if (filt_zp != 0) sum_a_blk[mi] += (int64_t)filt_zp * pie_sum_s16_aligned8(ad, k8);
            }
            for (int t = 0; t < n_tiles; t++) {
              int nt = t << 3, n_rem = (n_cnt - nt < 8) ? (n_cnt - nt) : 8;
              int16_t *b_dst = b_sram + (size_t)t * k_pad * 8;
              if (K_tot > BK || (b == 0 && m_blk == 0)) {
                pack_filter_tile8_oc_s16(filter, b_dst, k_blk, k_len, n_blk + nt, n_rem, K_tot, out_ch, filter_oiw);
                if (in_zp != 0 && b == 0 && m_blk == 0) {
                  __attribute__((aligned(16))) int64_t sb8[8];
                  pie_sumb8_s16_packed(b_dst, k_pad, sb8);
                  for (int j = 0; j < n_rem; j++) sum_b_panel[nt + j] += sb8[j];
                }
              }
              if (k_blk == 0) pie_gemm_mblk8_s16_vsmulas(a_sram, b_dst, k8, m_cnt, acc_blk + nt, acc_stride_bytes);
              else            pie_gemm_mblk8_s16_acc_vsmulas(a_sram, b_dst, k8, m_cnt, acc_blk + nt, acc_stride_bytes);
            }
          }
          for (int mi = 0; mi < m_cnt; mi++) {
            int64_t row_c = (filt_zp != 0) ? sum_a_blk[mi] : 0;
            int t_out = m_blk + mi;
            for (int j = 0; j < n_cnt; j++) {
              int oc = n_blk + j;
              int64_t val   = acc_blk[(size_t)mi * bn_stride + j];
              int64_t col_c = (bias ? bias[oc] : 0) + (in_zp != 0 ? (int64_t)in_zp * sum_b_panel[j] : 0) + (int64_t)K_tot * in_zp * filt_zp;
              pie_epilogue_store_scalar_s16(val + col_c + row_c, oc, ep, output, ((size_t)b * out_ch + oc) * out_len + t_out);
            }
          }
        }
      }
    }
    return 0;
  }

  /* Regime A: Native NCL (M = out_ch rows in a_sram, N = out_len cols in b_sram) */
  int BM = 0, BN = 0, BK = 0;
  if (!pie_choose_tile_dims_s16(out_ch, K_tot, out_len, a_avail, b_avail, acc_avail, false, &BM, &BN, &BK)) return -1;
  PieRequantParams rps_oc[64];
  int64_t sum_w_blk[64], col_const[64];

  if (K_tot <= BK) {
    int k_pad = (K_tot + 7) & ~7, k8 = k_pad >> 3;
    for (int m_blk = 0; m_blk < out_ch; m_blk += BM) {
      int m_cnt = (out_ch - m_blk < BM) ? (out_ch - m_blk) : BM;
      pack_ncl_filter_rows_s16(filter, a_sram, m_blk, m_cnt, 0, K_tot, K_tot, out_ch, filter_oiw);
      for (int mi = 0; mi < m_cnt; mi++) {
        int oc = m_blk + mi;
        if (use_int_rp) rps_oc[mi] = pie_make_requant_params(ep->out_mult[oc], ep->out_shift[oc]);
        sum_w_blk[mi] = (bias ? bias[oc] : 0)
                      + (in_zp != 0 ? (int64_t)in_zp * pie_sum_s16_aligned8(a_sram + (size_t)mi * k_pad, k8) : 0)
                      + (int64_t)K_tot * in_zp * filt_zp;
      }
      for (int b = 0; b < batch; b++) {
        const int16_t *x_b = input + (size_t)b * in_ch * in_len;
        for (int n_blk = 0; n_blk < out_len; n_blk += BN) {
          int n_cnt = (out_len - n_blk < BN) ? (out_len - n_blk) : BN;
          int n_tiles = (n_cnt + 7) >> 3, bn_stride = n_tiles << 3;
          int acc_stride_bytes = bn_stride * (int)sizeof(int64_t);
          for (int t = 0; t < n_tiles; t++) {
            int nt = t << 3, n_rem = (n_cnt - nt < 8) ? (n_cnt - nt) : 8;
            int16_t *b_dst = b_sram + (size_t)t * k_pad * 8;
            pack_ncl_input_tile8_s16(x_b, b_dst, 0, K_tot, n_blk + nt, n_rem, in_len, kernel_size, in_ch,
                                     stride, pad_left, dilation, filter_oiw, pad_val);
            if (filt_zp != 0) {
              __attribute__((aligned(16))) int64_t sb8[8];
              pie_sumb8_s16_packed(b_dst, k_pad, sb8);
              for (int j = 0; j < n_rem; j++) col_const[nt + j] = (int64_t)filt_zp * sb8[j];
            } else {
              memset(col_const + nt, 0, (size_t)n_rem * sizeof(int64_t));
            }
            pie_gemm_mblk8_s16_vsmulas(a_sram, b_dst, k8, m_cnt, acc_blk + nt, acc_stride_bytes);
          }
          
  for (int mi = 0; mi < m_cnt; mi++) {
              int oc = m_blk + mi;
              float fsc = use_int_rp ? 0.0f : ep->fscale[oc];
              PieEpilogue ep_oc = *ep;
              if (ep_oc.fbias) ep_oc.fbias += oc;
              pie_epilogue_ncl_row_s16_i64(acc_blk + (size_t)mi * bn_stride, col_const, &rps_oc[mi], fsc,
                                          sum_w_blk[mi], n_cnt, &ep_oc, output, ((size_t)b * out_ch + oc) * out_len + n_blk);
            }

        }
      }
    }
  } else {
    for (int b = 0; b < batch; b++) {
      const int16_t *x_b = input + (size_t)b * in_ch * in_len;
      for (int n_blk = 0; n_blk < out_len; n_blk += BN) {
        int n_cnt = (out_len - n_blk < BN) ? (out_len - n_blk) : BN;
        int n_tiles = (n_cnt + 7) >> 3, bn_stride = n_tiles << 3;
        int acc_stride_bytes = bn_stride * (int)sizeof(int64_t);
        memset(col_const, 0, (size_t)n_cnt * sizeof(int64_t));

        for (int m_blk = 0; m_blk < out_ch; m_blk += BM) {
          int m_cnt = (out_ch - m_blk < BM) ? (out_ch - m_blk) : BM;
          for (int mi = 0; mi < m_cnt; mi++) {
            int oc = m_blk + mi;
            if (use_int_rp) rps_oc[mi] = pie_make_requant_params(ep->out_mult[oc], ep->out_shift[oc]);
            sum_w_blk[mi] = (bias ? bias[oc] : 0) + (int64_t)K_tot * in_zp * filt_zp;
          }
          for (int k_blk = 0; k_blk < K_tot; k_blk += BK) {
            int k_len = (K_tot - k_blk < BK) ? (K_tot - k_blk) : BK;
            int k_pad = (k_len + 7) & ~7, k8 = k_pad >> 3;
            pack_ncl_filter_rows_s16(filter, a_sram, m_blk, m_cnt, k_blk, k_len, K_tot, out_ch, filter_oiw);
            if (in_zp != 0) {
              for (int mi = 0; mi < m_cnt; mi++) sum_w_blk[mi] += (int64_t)in_zp * pie_sum_s16_aligned8(a_sram + (size_t)mi * k_pad, k8);
            }
            for (int t = 0; t < n_tiles; t++) {
              int nt = t << 3, n_rem = (n_cnt - nt < 8) ? (n_cnt - nt) : 8;
              int16_t *b_dst = b_sram + (size_t)t * k_pad * 8;
              pack_ncl_input_tile8_s16(x_b, b_dst, k_blk, k_len, n_blk + nt, n_rem, in_len, kernel_size, in_ch,
                                       stride, pad_left, dilation, filter_oiw, pad_val);
              if (filt_zp != 0 && m_blk == 0) {
                __attribute__((aligned(16))) int64_t sb8[8];
                pie_sumb8_s16_packed(b_dst, k_pad, sb8);
                for (int j = 0; j < n_rem; j++) col_const[nt + j] += (int64_t)filt_zp * sb8[j];
              }
              if (k_blk == 0) pie_gemm_mblk8_s16_vsmulas(a_sram, b_dst, k8, m_cnt, acc_blk + nt, acc_stride_bytes);
              else            pie_gemm_mblk8_s16_acc_vsmulas(a_sram, b_dst, k8, m_cnt, acc_blk + nt, acc_stride_bytes);
            }
          }
for (int mi = 0; mi < m_cnt; mi++) {
          int oc = m_blk + mi;
          size_t y_off = ((size_t)b * out_ch + oc) * out_len + n_blk;
          float fsc = use_int_rp ? 0.0f : ep->fscale[oc];
          PieEpilogue ep_oc = *ep;
          if (ep_oc.fbias) ep_oc.fbias += oc;
          pie_epilogue_ncl_row_s16_i64(acc_blk + (size_t)mi * bn_stride, col_const, &rps_oc[mi], fsc,
                                       sum_w_blk[mi], n_cnt, &ep_oc, output, y_off);
        }
        
        }
      }
    }
  }
  return 0;
}

static int dw_conv1d_ncl_s16_core(const int16_t *input, const int16_t *filter, const int64_t *bias, void *output,
                                  int batch, int in_ch, int in_len, int depth_mult,
                                  int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                                  int32_t in_zp, int32_t filt_zp, const PieEpilogue *ep,
                                  void *a_scratch, size_t a_scratch_bytes,
                                  void *b_scratch, size_t b_scratch_bytes,
                                  void *acc_scratch, size_t acc_scratch_bytes) {
  if (!input || !filter || !output || !validate_epilogue(ep)) return -1;
  if (batch <= 0 || in_ch <= 0 || in_len <= 0 || depth_mult <= 0 ||
      kernel_size <= 0 || stride <= 0 || pad_left < 0 || pad_right < 0 || dilation <= 0) return -1;
  int eff_k = dilation * (kernel_size - 1) + 1;
  int num = in_len + pad_left + pad_right - eff_k;
  if (num < 0) return -1;
  int out_len = num / stride + 1, out_ch = in_ch * depth_mult;

  uint8_t *a_raw = NULL, *b_raw = NULL, *acc_raw = NULL;
  size_t a_avail = 0, b_avail = 0, acc_avail = 0;
  if (!pie_align_scratch_16(a_scratch, a_scratch_bytes, &a_raw, &a_avail) ||
      !pie_align_scratch_16(b_scratch, b_scratch_bytes, &b_raw, &b_avail) ||
      !pie_align_scratch_16(acc_scratch, acc_scratch_bytes, &acc_raw, &acc_avail)) return -1;
  if (a_avail < 48 || b_avail < 48 || acc_avail < 64) return -1;

  pie_ensure_enabled();
  const bool use_int_rp = (ep->mode == PIE_EPILOGUE_INT || ep->mode == PIE_EPILOGUE_LUT || ep->mode == PIE_EPILOGUE_DQ);
  size_t min_ab = (a_avail < b_avail) ? a_avail : b_avail;
  int kw_max = (int)((min_ab - 32u) >> 4);

  if (out_len >= 8 && in_zp >= -32767 && in_zp <= 32768 && kw_max >= 1 && kernel_size <= kw_max) {
    const int16_t pad_val = (int16_t)(-in_zp);
    int16_t *x_tile = (int16_t *)a_raw, *w_tile = (int16_t *)b_raw;
    int64_t *acc8   = (int64_t *)acc_raw;
    int t_aligned   = out_len & ~7;
    __attribute__((aligned(16))) int64_t sumx8[8];
    int64_t col_const[8];

    for (int b = 0; b < batch; b++) {
      const int16_t *x_b = input + (size_t)b * in_ch * in_len;
      for (int ic = 0; ic < in_ch; ic++) {
        const int16_t *x_ic = x_b + (size_t)ic * in_len;
        for (int dm = 0; dm < depth_mult; dm++) {
          int oc = ic * depth_mult + dm;
          PieEpilogue ep_oc = *ep;
          if (ep_oc.fbias) ep_oc.fbias += oc
          ;
          const int16_t *w_oc = filter + (size_t)oc * kernel_size;
          PieRequantParams rp = use_int_rp ? pie_make_requant_params(ep->out_mult[oc], ep->out_shift[oc]) : (PieRequantParams){0};
          float fsc = use_int_rp ? 0.0f : ep->fscale[oc];
          int64_t sum_w = 0;
          for (int kw = 0; kw < kernel_size; kw++) { fill_ncl_s16(w_tile + (size_t)kw * 8, w_oc[kw], 8); sum_w += w_oc[kw]; }
          int64_t oc_const = (bias ? bias[oc] : 0) + (int64_t)in_zp * sum_w + (int64_t)kernel_size * in_zp * filt_zp;

          for (int t0 = 0; t0 < t_aligned; t0 += 8) {
            for (int kw = 0; kw < kernel_size; kw++) {
              int16_t *d = x_tile + (size_t)kw * 8;
              int t_in0 = t0 * stride - pad_left + kw * dilation;
              if (stride == 1 && t_in0 >= 0 && t_in0 + 8 <= in_len) memcpy(d, x_ic + t_in0, 16);
              else for (int j = 0; j < 8; j++) { int ti = t_in0 + j * stride; d[j] = ((unsigned)ti < (unsigned)in_len) ? x_ic[ti] : pad_val; }
            }
            pie_dw1d_tile8_s16(x_tile, w_tile, kernel_size, acc8);
            if (filt_zp != 0) {
              pie_sumb8_s16_packed(x_tile, kernel_size, sumx8);
              for (int j = 0; j < 8; j++) col_const[j] = (int64_t)filt_zp * sumx8[j];
            } else {
              memset(col_const, 0, sizeof(col_const));
            }
            pie_epilogue_ncl_row_s16_i64(acc8, col_const, &rp, fsc, oc_const, 8, &ep_oc, output, ((size_t)b * out_ch + oc) * out_len + t0);
          }
          for (int t = t_aligned; t < out_len; t++) {
            int64_t acc = bias ? bias[oc] : 0;
            for (int kw = 0; kw < kernel_size; kw++) {
              int ti = t * stride - pad_left + kw * dilation;
              if ((unsigned)ti < (unsigned)in_len) acc += (int64_t)(x_ic[ti] + in_zp) * (int64_t)(w_oc[kw] + filt_zp);
            }
            pie_epilogue_store_scalar_s16(acc, oc, ep, output, ((size_t)b * out_ch + oc) * out_len + t);
          }
        }
      }
    }
    return 0;
  }

  for (int b = 0; b < batch; b++) {
    const int16_t *x_b = input + (size_t)b * in_ch * in_len;
    for (int ic = 0; ic < in_ch; ic++) {
      const int16_t *x_ic = x_b + (size_t)ic * in_len;
      for (int dm = 0; dm < depth_mult; dm++) {
        int oc = ic * depth_mult + dm;
        const int16_t *w_oc = filter + (size_t)oc * kernel_size;
        for (int t = 0; t < out_len; t++) {
          int64_t acc = bias ? bias[oc] : 0;
          for (int kw = 0; kw < kernel_size; kw++) {
            int ti = t * stride - pad_left + kw * dilation;
            if ((unsigned)ti < (unsigned)in_len) acc += (int64_t)(x_ic[ti] + in_zp) * (int64_t)(w_oc[kw] + filt_zp);
          }
          pie_epilogue_store_scalar_s16(acc, oc, ep, output, ((size_t)b * out_ch + oc) * out_len + t);
        }
      }
    }
  }
  return 0;
}

int conv1d_ncl_s16_simd(const int16_t *i, const int16_t *f, const int64_t *bi, int16_t *o, int B, int C, int L, int OC, int K, int S, int pL, int pR, int D, bool oiw, int32_t iz, int32_t fz, const int32_t *m, const int32_t *sh, int32_t oz, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx) {
  PieEpilogue ep = {PIE_EPILOGUE_INT, m, sh, NULL, NULL, 0.0f, oz, mn, mx};
  return conv1d_ncl_s16_core(i, f, bi, o, B, C, L, OC, K, S, pL, pR, D, oiw, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int conv1d_ncl_s16_lut_simd(const int16_t *i, const int16_t *f, const int64_t *bi, int16_t *o, int B, int C, int L, int OC, int K, int S, int pL, int pR, int D, bool oiw, int32_t iz, int32_t fz, const int32_t *m, const int32_t *sh, const int16_t *lut, int32_t oz, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx) {
  PieEpilogue ep = {PIE_EPILOGUE_LUT, m, sh, NULL, lut, 0.0f, oz, mn, mx};
  return conv1d_ncl_s16_core(i, f, bi, o, B, C, L, OC, K, S, pL, pR, D, oiw, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int conv1d_ncl_s16_flut_simd(const int16_t *i, const int16_t *f, const int64_t *bi, int16_t *o, int B, int C, int L, int OC, int K, int S, int pL, int pR, int D, bool oiw, int32_t iz, int32_t fz, const float *sc, const int16_t *lut, int32_t oz, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx) {
  PieEpilogue ep = {PIE_EPILOGUE_FLUT, NULL, NULL, sc, lut, 0.0f, oz, mn, mx};
  return conv1d_ncl_s16_core(i, f, bi, o, B, C, L, OC, K, S, pL, pR, D, oiw, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int conv1d_ncl_s16_fscale_simd(const int16_t *i, const int16_t *f, const int64_t *bi, int16_t *o, int B, int C, int L, int OC, int K, int S, int pL, int pR, int D, bool oiw, int32_t iz, int32_t fz, const float *sc, int32_t oz, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx) {
  PieEpilogue ep = {PIE_EPILOGUE_FSCALE, NULL, NULL, sc, NULL, 0.0f, oz, mn, mx};
  return conv1d_ncl_s16_core(i, f, bi, o, B, C, L, OC, K, S, pL, pR, D, oiw, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int conv1d_ncl_s16_f32_simd(const int16_t *i, const int16_t *f, const int64_t *bi, float *o, int B, int C, int L, int OC, int K, int S, int pL, int pR, int D, bool oiw, int32_t iz, int32_t fz, const float *sc, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb) {
  PieEpilogue ep = {PIE_EPILOGUE_F32, NULL, NULL, sc, NULL, 0.0f, 0, 0, 0};
  return conv1d_ncl_s16_core(i, f, bi, o, B, C, L, OC, K, S, pL, pR, D, oiw, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int conv1d_ncl_s16_dq_simd(const int16_t *i, const int16_t *f, const int64_t *bi, float *o, int B, int C, int L, int OC, int K, int S, int pL, int pR, int D, bool oiw, int32_t iz, int32_t fz, const int32_t *m, const int32_t *sh, int32_t oz, float ys, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx) {
  PieEpilogue ep = {PIE_EPILOGUE_DQ, m, sh, NULL, NULL, ys, oz, mn, mx};
  return conv1d_ncl_s16_core(i, f, bi, o, B, C, L, OC, K, S, pL, pR, D, oiw, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int conv1d_ncl_s16_fscale_dq_simd(const int16_t *i, const int16_t *f, const int64_t *bi, float *o, int B, int C, int L, int OC, int K, int S, int pL, int pR, int D, bool oiw, int32_t iz, int32_t fz, const float *sc, int32_t oz, float ys, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx) {
  PieEpilogue ep = {PIE_EPILOGUE_FSCALE_DQ, NULL, NULL, sc, NULL, ys, oz, mn, mx};
  return conv1d_ncl_s16_core(i, f, bi, o, B, C, L, OC, K, S, pL, pR, D, oiw, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}

int depthwise_conv1d_ncl_s16_simd(const int16_t *i, const int16_t *f, const int64_t *bi, int16_t *o, int B, int C, int L, int dm, int K, int S, int pL, int pR, int D, int32_t iz, int32_t fz, const int32_t *m, const int32_t *sh, int32_t oz, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx) {
  PieEpilogue ep = {PIE_EPILOGUE_INT, m, sh, NULL, NULL, 0.0f, oz, mn, mx};
  return dw_conv1d_ncl_s16_core(i, f, bi, o, B, C, L, dm, K, S, pL, pR, D, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int depthwise_conv1d_ncl_s16_lut_simd(const int16_t *i, const int16_t *f, const int64_t *bi, int16_t *o, int B, int C, int L, int dm, int K, int S, int pL, int pR, int D, int32_t iz, int32_t fz, const int32_t *m, const int32_t *sh, const int16_t *lut, int32_t oz, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx) {
  PieEpilogue ep = {PIE_EPILOGUE_LUT, m, sh, NULL, lut, 0.0f, oz, mn, mx};
  return dw_conv1d_ncl_s16_core(i, f, bi, o, B, C, L, dm, K, S, pL, pR, D, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int depthwise_conv1d_ncl_s16_flut_simd(const int16_t *i, const int16_t *f, const int64_t *bi, int16_t *o, int B, int C, int L, int dm, int K, int S, int pL, int pR, int D, int32_t iz, int32_t fz, const float *sc, const int16_t *lut, int32_t oz, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx) {
  PieEpilogue ep = {PIE_EPILOGUE_FLUT, NULL, NULL, sc, lut, 0.0f, oz, mn, mx};
  return dw_conv1d_ncl_s16_core(i, f, bi, o, B, C, L, dm, K, S, pL, pR, D, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int depthwise_conv1d_ncl_s16_fscale_simd(const int16_t *i, const int16_t *f, const int64_t *bi, int16_t *o, int B, int C, int L, int dm, int K, int S, int pL, int pR, int D, int32_t iz, int32_t fz, const float *sc, int32_t oz, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx) {
  PieEpilogue ep = {PIE_EPILOGUE_FSCALE, NULL, NULL, sc, NULL, 0.0f, oz, mn, mx};
  return dw_conv1d_ncl_s16_core(i, f, bi, o, B, C, L, dm, K, S, pL, pR, D, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int depthwise_conv1d_ncl_s16_f32_simd(const int16_t *i, const int16_t *f, const int64_t *bi, float *o, int B, int C, int L, int dm, int K, int S, int pL, int pR, int D, int32_t iz, int32_t fz, const float *sc, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb) {
  PieEpilogue ep = {PIE_EPILOGUE_F32, NULL, NULL, sc, NULL, 0.0f, 0, 0, 0};
  return dw_conv1d_ncl_s16_core(i, f, bi, o, B, C, L, dm, K, S, pL, pR, D, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int depthwise_conv1d_ncl_s16_dq_simd(const int16_t *i, const int16_t *f, const int64_t *bi, float *o, int B, int C, int L, int dm, int K, int S, int pL, int pR, int D, int32_t iz, int32_t fz, const int32_t *m, const int32_t *sh, int32_t oz, float ys, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx) {
  PieEpilogue ep = {PIE_EPILOGUE_DQ, m, sh, NULL, NULL, ys, oz, mn, mx};
  return dw_conv1d_ncl_s16_core(i, f, bi, o, B, C, L, dm, K, S, pL, pR, D, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int depthwise_conv1d_ncl_s16_fscale_dq_simd(const int16_t *i, const int16_t *f, const int64_t *bi, float *o, int B, int C, int L, int dm, int K, int S, int pL, int pR, int D, int32_t iz, int32_t fz, const float *sc, int32_t oz, float ys, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx) {
  PieEpilogue ep = {PIE_EPILOGUE_FSCALE_DQ, NULL, NULL, sc, NULL, ys, oz, mn, mx};
  return dw_conv1d_ncl_s16_core(i, f, bi, o, B, C, L, dm, K, S, pL, pR, D, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}




int conv1d_ncl_s8_f32_fbias_simd(const int8_t *i, const int8_t *f, const float *bi, float *o, int B, int C, int L, int OC, int K, int S, int pL, int pR, int D, bool oiw, int32_t iz, int32_t fz, const float *sc, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb) {
  PieEpilogue ep = {PIE_EPILOGUE_F32, NULL, NULL, sc, NULL, 0.0f, 0, 0, 0, bi};
  return conv1d_ncl_s8_core(i, f, NULL, o, B, C, L, OC, K, S, pL, pR, D, oiw, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int conv1d_ncl_u8_f32_fbias_simd(const uint8_t *i, const uint8_t *f, const float *bi, float *o, int B, int C, int L, int OC, int K, int S, int pL, int pR, int D, bool oiw, int32_t iz, int32_t fz, const float *sc, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb) {
  PieEpilogue ep = {PIE_EPILOGUE_F32, NULL, NULL, sc, NULL, 0.0f, 0, 0, 0, bi};
  return conv1d_ncl_u8_core(i, f, NULL, o, B, C, L, OC, K, S, pL, pR, D, oiw, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int conv1d_ncl_s16_f32_fbias_simd(const int16_t *i, const int16_t *f, const float *bi, float *o, int B, int C, int L, int OC, int K, int S, int pL, int pR, int D, bool oiw, int32_t iz, int32_t fz, const float *sc, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb) {
  PieEpilogue ep = {PIE_EPILOGUE_F32, NULL, NULL, sc, NULL, 0.0f, 0, 0, 0, bi};
  return conv1d_ncl_s16_core(i, f, NULL, o, B, C, L, OC, K, S, pL, pR, D, oiw, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int depthwise_conv1d_ncl_s8_f32_fbias_simd(const int8_t *i, const int8_t *f, const float *bi, float *o, int B, int C, int L, int dm, int K, int S, int pL, int pR, int D, int32_t iz, int32_t fz, const float *sc, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb) {
  PieEpilogue ep = {PIE_EPILOGUE_F32, NULL, NULL, sc, NULL, 0.0f, 0, 0, 0, bi};
  return dw_conv1d_ncl_s8_core(i, f, NULL, o, B, C, L, dm, K, S, pL, pR, D, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int depthwise_conv1d_ncl_u8_f32_fbias_simd(const uint8_t *i, const uint8_t *f, const float *bi, float *o, int B, int C, int L, int dm, int K, int S, int pL, int pR, int D, int32_t iz, int32_t fz, const float *sc, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb) {
  PieEpilogue ep = {PIE_EPILOGUE_F32, NULL, NULL, sc, NULL, 0.0f, 0, 0, 0, bi};
  return dw_conv1d_ncl_u8_core(i, f, NULL, o, B, C, L, dm, K, S, pL, pR, D, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}
int depthwise_conv1d_ncl_s16_f32_fbias_simd(const int16_t *i, const int16_t *f, const float *bi, float *o, int B, int C, int L, int dm, int K, int S, int pL, int pR, int D, int32_t iz, int32_t fz, const float *sc, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb) {
  PieEpilogue ep = {PIE_EPILOGUE_F32, NULL, NULL, sc, NULL, 0.0f, 0, 0, 0, bi};
  return dw_conv1d_ncl_s16_core(i, f, NULL, o, B, C, L, dm, K, S, pL, pR, D, iz, fz, &ep, as, ab, bs, bb, cs, cb);
}