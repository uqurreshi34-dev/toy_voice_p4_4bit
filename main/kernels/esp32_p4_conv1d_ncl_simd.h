#ifndef ESP32_P4_CONV1D_NCL_SIMD_H
#define ESP32_P4_CONV1D_NCL_SIMD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ESP32_P4_CONV1D_NCL_MIN_A_SCRATCH   64u
#define ESP32_P4_CONV1D_NCL_MIN_B_SCRATCH   304u
#define ESP32_P4_CONV1D_NCL_MIN_ACC_SCRATCH 80u

#ifdef __cplusplus
#define PIE_NCL_S8_MIN = -128
#define PIE_NCL_S8_MAX = 127
#define PIE_NCL_U8_MIN = 0
#define PIE_NCL_U8_MAX = 255
#else
#define PIE_NCL_S8_MIN
#define PIE_NCL_S8_MAX
#define PIE_NCL_U8_MIN
#define PIE_NCL_U8_MAX
#endif


#ifdef __cplusplus
#define PIE_NCL_S16_MIN = -32768
#define PIE_NCL_S16_MAX = 32767
#else
#define PIE_NCL_S16_MIN
#define PIE_NCL_S16_MAX
#endif
/* Standard Conv1D NCL */
int conv1d_ncl_s8_simd(const int8_t *input, const int8_t *filter, const int32_t *bias, int8_t *output,
                       int batch, int in_ch, int in_len, int out_ch,
                       int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                       bool filter_oiw, int32_t in_zp, int32_t filt_zp,
                       const int32_t *out_mult, const int32_t *out_shift, int32_t out_zp,
                       void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                       void *acc_scratch, size_t acc_scratch_bytes,
                       int32_t out_min PIE_NCL_S8_MIN, int32_t out_max PIE_NCL_S8_MAX);

int conv1d_ncl_u8_simd(const uint8_t *input, const uint8_t *filter, const int32_t *bias, uint8_t *output,
                       int batch, int in_ch, int in_len, int out_ch,
                       int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                       bool filter_oiw, int32_t in_zp, int32_t filt_zp,
                       const int32_t *out_mult, const int32_t *out_shift, int32_t out_zp,
                       void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                       void *acc_scratch, size_t acc_scratch_bytes,
                       int32_t out_min PIE_NCL_U8_MIN, int32_t out_max PIE_NCL_U8_MAX);

int conv1d_ncl_s8_lut_simd(const int8_t *input, const int8_t *filter, const int32_t *bias, int8_t *output,
                           int batch, int in_ch, int in_len, int out_ch,
                           int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                           bool filter_oiw, int32_t in_zp, int32_t filt_zp,
                           const int32_t *out_mult, const int32_t *out_shift, const int8_t *lut, int32_t out_zp,
                           void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                           void *acc_scratch, size_t acc_scratch_bytes,
                           int32_t out_min PIE_NCL_S8_MIN, int32_t out_max PIE_NCL_S8_MAX);

int conv1d_ncl_u8_lut_simd(const uint8_t *input, const uint8_t *filter, const int32_t *bias, uint8_t *output,
                           int batch, int in_ch, int in_len, int out_ch,
                           int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                           bool filter_oiw, int32_t in_zp, int32_t filt_zp,
                           const int32_t *out_mult, const int32_t *out_shift, const uint8_t *lut, int32_t out_zp,
                           void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                           void *acc_scratch, size_t acc_scratch_bytes,
                           int32_t out_min PIE_NCL_U8_MIN, int32_t out_max PIE_NCL_U8_MAX);

int conv1d_ncl_s8_flut_simd(const int8_t *input, const int8_t *filter, const int32_t *bias, int8_t *output,
                            int batch, int in_ch, int in_len, int out_ch,
                            int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                            bool filter_oiw, int32_t in_zp, int32_t filt_zp,
                            const float *scale, const int8_t *lut, int32_t out_zp,
                            void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                            void *acc_scratch, size_t acc_scratch_bytes,
                            int32_t out_min PIE_NCL_S8_MIN, int32_t out_max PIE_NCL_S8_MAX);

int conv1d_ncl_u8_flut_simd(const uint8_t *input, const uint8_t *filter, const int32_t *bias, uint8_t *output,
                            int batch, int in_ch, int in_len, int out_ch,
                            int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                            bool filter_oiw, int32_t in_zp, int32_t filt_zp,
                            const float *scale, const uint8_t *lut, int32_t out_zp,
                            void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                            void *acc_scratch, size_t acc_scratch_bytes,
                            int32_t out_min PIE_NCL_U8_MIN, int32_t out_max PIE_NCL_U8_MAX);

int conv1d_ncl_s8_fscale_simd(const int8_t *input, const int8_t *filter, const int32_t *bias, int8_t *output,
                              int batch, int in_ch, int in_len, int out_ch,
                              int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                              bool filter_oiw, int32_t in_zp, int32_t filt_zp,
                              const float *scale, int32_t out_zp,
                              void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                              void *acc_scratch, size_t acc_scratch_bytes,
                              int32_t out_min PIE_NCL_S8_MIN, int32_t out_max PIE_NCL_S8_MAX);

int conv1d_ncl_u8_fscale_simd(const uint8_t *input, const uint8_t *filter, const int32_t *bias, uint8_t *output,
                              int batch, int in_ch, int in_len, int out_ch,
                              int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                              bool filter_oiw, int32_t in_zp, int32_t filt_zp,
                              const float *scale, int32_t out_zp,
                              void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                              void *acc_scratch, size_t acc_scratch_bytes,
                              int32_t out_min PIE_NCL_U8_MIN, int32_t out_max PIE_NCL_U8_MAX);

int conv1d_ncl_s8_f32_simd(const int8_t *input, const int8_t *filter, const int32_t *bias, float *output,
                           int batch, int in_ch, int in_len, int out_ch,
                           int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                           bool filter_oiw, int32_t in_zp, int32_t filt_zp, const float *out_scale,
                           void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                           void *acc_scratch, size_t acc_scratch_bytes);

int conv1d_ncl_u8_f32_simd(const uint8_t *input, const uint8_t *filter, const int32_t *bias, float *output,
                           int batch, int in_ch, int in_len, int out_ch,
                           int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                           bool filter_oiw, int32_t in_zp, int32_t filt_zp, const float *out_scale,
                           void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                           void *acc_scratch, size_t acc_scratch_bytes);

int conv1d_ncl_s8_dq_simd(const int8_t *input, const int8_t *filter, const int32_t *bias, float *output,
                          int batch, int in_ch, int in_len, int out_ch,
                          int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                          bool filter_oiw, int32_t in_zp, int32_t filt_zp,
                          const int32_t *out_mult, const int32_t *out_shift, int32_t out_zp, float y_scale,
                          void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                          void *acc_scratch, size_t acc_scratch_bytes,
                          int32_t out_min PIE_NCL_S8_MIN, int32_t out_max PIE_NCL_S8_MAX);

int conv1d_ncl_u8_dq_simd(const uint8_t *input, const uint8_t *filter, const int32_t *bias, float *output,
                          int batch, int in_ch, int in_len, int out_ch,
                          int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                          bool filter_oiw, int32_t in_zp, int32_t filt_zp,
                          const int32_t *out_mult, const int32_t *out_shift, int32_t out_zp, float y_scale,
                          void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                          void *acc_scratch, size_t acc_scratch_bytes,
                          int32_t out_min PIE_NCL_U8_MIN, int32_t out_max PIE_NCL_U8_MAX);

int conv1d_ncl_s8_fscale_dq_simd(const int8_t *input, const int8_t *filter, const int32_t *bias, float *output,
                                 int batch, int in_ch, int in_len, int out_ch,
                                 int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                                 bool filter_oiw, int32_t in_zp, int32_t filt_zp,
                                 const float *scale, int32_t out_zp, float y_scale,
                                 void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                                 void *acc_scratch, size_t acc_scratch_bytes,
                                 int32_t out_min PIE_NCL_S8_MIN, int32_t out_max PIE_NCL_S8_MAX);

int conv1d_ncl_u8_fscale_dq_simd(const uint8_t *input, const uint8_t *filter, const int32_t *bias, float *output,
                                 int batch, int in_ch, int in_len, int out_ch,
                                 int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                                 bool filter_oiw, int32_t in_zp, int32_t filt_zp,
                                 const float *scale, int32_t out_zp, float y_scale,
                                 void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                                 void *acc_scratch, size_t acc_scratch_bytes,
                                 int32_t out_min PIE_NCL_U8_MIN, int32_t out_max PIE_NCL_U8_MAX);
/* Depthwise Conv1D NCL: filter [in_ch * depth_mult, kernel_size] */
int depthwise_conv1d_ncl_s8_simd(const int8_t *input, const int8_t *filter, const int32_t *bias, int8_t *output,
                                 int batch, int in_ch, int in_len, int depth_mult,
                                 int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                                 int32_t in_zp, int32_t filt_zp,
                                 const int32_t *out_mult, const int32_t *out_shift, int32_t out_zp,
                                 void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                                 void *acc_scratch, size_t acc_scratch_bytes,
                                 int32_t out_min PIE_NCL_S8_MIN, int32_t out_max PIE_NCL_S8_MAX);

int depthwise_conv1d_ncl_u8_simd(const uint8_t *input, const uint8_t *filter, const int32_t *bias, uint8_t *output,
                                 int batch, int in_ch, int in_len, int depth_mult,
                                 int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                                 int32_t in_zp, int32_t filt_zp,
                                 const int32_t *out_mult, const int32_t *out_shift, int32_t out_zp,
                                 void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                                 void *acc_scratch, size_t acc_scratch_bytes,
                                 int32_t out_min PIE_NCL_U8_MIN, int32_t out_max PIE_NCL_U8_MAX);




/* Depthwise Conv1D NCL */
int depthwise_conv1d_ncl_s8_lut_simd(const int8_t *input, const int8_t *filter, const int32_t *bias, int8_t *output,
                                     int batch, int in_ch, int in_len, int depth_mult,
                                     int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                                     int32_t in_zp, int32_t filt_zp,
                                     const int32_t *out_mult, const int32_t *out_shift, const int8_t *lut, int32_t out_zp,
                                     void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                                     void *acc_scratch, size_t acc_scratch_bytes,
                                     int32_t out_min PIE_NCL_S8_MIN, int32_t out_max PIE_NCL_S8_MAX);

int depthwise_conv1d_ncl_u8_lut_simd(const uint8_t *input, const uint8_t *filter, const int32_t *bias, uint8_t *output,
                                     int batch, int in_ch, int in_len, int depth_mult,
                                     int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                                     int32_t in_zp, int32_t filt_zp,
                                     const int32_t *out_mult, const int32_t *out_shift, const uint8_t *lut, int32_t out_zp,
                                     void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                                     void *acc_scratch, size_t acc_scratch_bytes,
                                     int32_t out_min PIE_NCL_U8_MIN, int32_t out_max PIE_NCL_U8_MAX);

int depthwise_conv1d_ncl_s8_flut_simd(const int8_t *input, const int8_t *filter, const int32_t *bias, int8_t *output,
                                      int batch, int in_ch, int in_len, int depth_mult,
                                      int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                                      int32_t in_zp, int32_t filt_zp,
                                      const float *scale, const int8_t *lut, int32_t out_zp,
                                      void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                                      void *acc_scratch, size_t acc_scratch_bytes,
                                      int32_t out_min PIE_NCL_S8_MIN, int32_t out_max PIE_NCL_S8_MAX);

int depthwise_conv1d_ncl_u8_flut_simd(const uint8_t *input, const uint8_t *filter, const int32_t *bias, uint8_t *output,
                                      int batch, int in_ch, int in_len, int depth_mult,
                                      int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                                      int32_t in_zp, int32_t filt_zp,
                                      const float *scale, const uint8_t *lut, int32_t out_zp,
                                      void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                                      void *acc_scratch, size_t acc_scratch_bytes,
                                      int32_t out_min PIE_NCL_U8_MIN, int32_t out_max PIE_NCL_U8_MAX);




int depthwise_conv1d_ncl_s8_fscale_simd(const int8_t *input, const int8_t *filter, const int32_t *bias, int8_t *output,
                                        int batch, int in_ch, int in_len, int depth_mult,
                                        int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                                        int32_t in_zp, int32_t filt_zp,
                                        const float *scale, int32_t out_zp,
                                        void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                                        void *acc_scratch, size_t acc_scratch_bytes,
                                        int32_t out_min PIE_NCL_S8_MIN, int32_t out_max PIE_NCL_S8_MAX);

int depthwise_conv1d_ncl_u8_fscale_simd(const uint8_t *input, const uint8_t *filter, const int32_t *bias, uint8_t *output,
                                        int batch, int in_ch, int in_len, int depth_mult,
                                        int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                                        int32_t in_zp, int32_t filt_zp,
                                        const float *scale, int32_t out_zp,
                                        void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                                        void *acc_scratch, size_t acc_scratch_bytes,
                                        int32_t out_min PIE_NCL_U8_MIN, int32_t out_max PIE_NCL_U8_MAX);

int depthwise_conv1d_ncl_s8_f32_simd(const int8_t *input, const int8_t *filter, const int32_t *bias, float *output,
                                     int batch, int in_ch, int in_len, int depth_mult,
                                     int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                                     int32_t in_zp, int32_t filt_zp, const float *out_scale,
                                     void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                                     void *acc_scratch, size_t acc_scratch_bytes);

int depthwise_conv1d_ncl_u8_f32_simd(const uint8_t *input, const uint8_t *filter, const int32_t *bias, float *output,
                                     int batch, int in_ch, int in_len, int depth_mult,
                                     int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                                     int32_t in_zp, int32_t filt_zp, const float *out_scale,
                                     void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                                     void *acc_scratch, size_t acc_scratch_bytes);

int depthwise_conv1d_ncl_s8_dq_simd(const int8_t *input, const int8_t *filter, const int32_t *bias, float *output,
                                    int batch, int in_ch, int in_len, int depth_mult,
                                    int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                                    int32_t in_zp, int32_t filt_zp,
                                    const int32_t *out_mult, const int32_t *out_shift, int32_t out_zp, float y_scale,
                                    void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                                    void *acc_scratch, size_t acc_scratch_bytes,
                                    int32_t out_min PIE_NCL_S8_MIN, int32_t out_max PIE_NCL_S8_MAX);

int depthwise_conv1d_ncl_u8_dq_simd(const uint8_t *input, const uint8_t *filter, const int32_t *bias, float *output,
                                    int batch, int in_ch, int in_len, int depth_mult,
                                    int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                                    int32_t in_zp, int32_t filt_zp,
                                    const int32_t *out_mult, const int32_t *out_shift, int32_t out_zp, float y_scale,
                                    void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                                    void *acc_scratch, size_t acc_scratch_bytes,
                                    int32_t out_min PIE_NCL_U8_MIN, int32_t out_max PIE_NCL_U8_MAX);

int depthwise_conv1d_ncl_s8_fscale_dq_simd(const int8_t *input, const int8_t *filter, const int32_t *bias, float *output,
                                           int batch, int in_ch, int in_len, int depth_mult,
                                           int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                                           int32_t in_zp, int32_t filt_zp,
                                           const float *scale, int32_t out_zp, float y_scale,
                                           void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                                           void *acc_scratch, size_t acc_scratch_bytes,
                                           int32_t out_min PIE_NCL_S8_MIN, int32_t out_max PIE_NCL_S8_MAX);

int depthwise_conv1d_ncl_u8_fscale_dq_simd(const uint8_t *input, const uint8_t *filter, const int32_t *bias, float *output,
                                           int batch, int in_ch, int in_len, int depth_mult,
                                           int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                                           int32_t in_zp, int32_t filt_zp,
                                           const float *scale, int32_t out_zp, float y_scale,
                                           void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                                           void *acc_scratch, size_t acc_scratch_bytes,
                                           int32_t out_min PIE_NCL_U8_MIN, int32_t out_max PIE_NCL_U8_MAX);


/* ============================================================================
 * Conv1D NCL S16 (8-Lane, All 7 Epilogue Modes; lut is 513-entry int16_t)
 * ============================================================================ */
int conv1d_ncl_s16_simd(const int16_t *input, const int16_t *filter, const int64_t *bias, int16_t *output,
                        int batch, int in_ch, int in_len, int out_ch,
                        int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                        bool filter_oiw, int32_t in_zp, int32_t filt_zp,
                        const int32_t *out_mult, const int32_t *out_shift, int32_t out_zp,
                        void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                        void *acc_scratch, size_t acc_scratch_bytes,
                        int32_t out_min PIE_NCL_S16_MIN, int32_t out_max PIE_NCL_S16_MAX);

int conv1d_ncl_s16_lut_simd(const int16_t *input, const int16_t *filter, const int64_t *bias, int16_t *output,
                            int batch, int in_ch, int in_len, int out_ch,
                            int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                            bool filter_oiw, int32_t in_zp, int32_t filt_zp,
                            const int32_t *out_mult, const int32_t *out_shift, const int16_t *lut, int32_t out_zp,
                            void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                            void *acc_scratch, size_t acc_scratch_bytes,
                            int32_t out_min PIE_NCL_S16_MIN, int32_t out_max PIE_NCL_S16_MAX);

int conv1d_ncl_s16_flut_simd(const int16_t *input, const int16_t *filter, const int64_t *bias, int16_t *output,
                             int batch, int in_ch, int in_len, int out_ch,
                             int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                             bool filter_oiw, int32_t in_zp, int32_t filt_zp,
                             const float *scale, const int16_t *lut, int32_t out_zp,
                             void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                             void *acc_scratch, size_t acc_scratch_bytes,
                             int32_t out_min PIE_NCL_S16_MIN, int32_t out_max PIE_NCL_S16_MAX);

int conv1d_ncl_s16_fscale_simd(const int16_t *input, const int16_t *filter, const int64_t *bias, int16_t *output,
                               int batch, int in_ch, int in_len, int out_ch,
                               int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                               bool filter_oiw, int32_t in_zp, int32_t filt_zp,
                               const float *scale, int32_t out_zp,
                               void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                               void *acc_scratch, size_t acc_scratch_bytes,
                               int32_t out_min PIE_NCL_S16_MIN, int32_t out_max PIE_NCL_S16_MAX);

int conv1d_ncl_s16_f32_simd(const int16_t *input, const int16_t *filter, const int64_t *bias, float *output,
                            int batch, int in_ch, int in_len, int out_ch,
                            int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                            bool filter_oiw, int32_t in_zp, int32_t filt_zp, const float *out_scale,
                            void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                            void *acc_scratch, size_t acc_scratch_bytes);

int conv1d_ncl_s16_dq_simd(const int16_t *input, const int16_t *filter, const int64_t *bias, float *output,
                           int batch, int in_ch, int in_len, int out_ch,
                           int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                           bool filter_oiw, int32_t in_zp, int32_t filt_zp,
                           const int32_t *out_mult, const int32_t *out_shift, int32_t out_zp, float y_scale,
                           void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                           void *acc_scratch, size_t acc_scratch_bytes,
                           int32_t out_min PIE_NCL_S16_MIN, int32_t out_max PIE_NCL_S16_MAX);

int conv1d_ncl_s16_fscale_dq_simd(const int16_t *input, const int16_t *filter, const int64_t *bias, float *output,
                                  int batch, int in_ch, int in_len, int out_ch,
                                  int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                                  bool filter_oiw, int32_t in_zp, int32_t filt_zp,
                                  const float *scale, int32_t out_zp, float y_scale,
                                  void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                                  void *acc_scratch, size_t acc_scratch_bytes,
                                  int32_t out_min PIE_NCL_S16_MIN, int32_t out_max PIE_NCL_S16_MAX);

/* Depthwise Conv1D NCL S16 */
int depthwise_conv1d_ncl_s16_simd(const int16_t *input, const int16_t *filter, const int64_t *bias, int16_t *output,
                                  int batch, int in_ch, int in_len, int depth_mult,
                                  int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                                  int32_t in_zp, int32_t filt_zp,
                                  const int32_t *out_mult, const int32_t *out_shift, int32_t out_zp,
                                  void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                                  void *acc_scratch, size_t acc_scratch_bytes,
                                  int32_t out_min PIE_NCL_S16_MIN, int32_t out_max PIE_NCL_S16_MAX);

int depthwise_conv1d_ncl_s16_lut_simd(const int16_t *input, const int16_t *filter, const int64_t *bias, int16_t *output,
                                      int batch, int in_ch, int in_len, int depth_mult,
                                      int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                                      int32_t in_zp, int32_t filt_zp,
                                      const int32_t *out_mult, const int32_t *out_shift, const int16_t *lut, int32_t out_zp,
                                      void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                                      void *acc_scratch, size_t acc_scratch_bytes,
                                      int32_t out_min PIE_NCL_S16_MIN, int32_t out_max PIE_NCL_S16_MAX);

int depthwise_conv1d_ncl_s16_flut_simd(const int16_t *input, const int16_t *filter, const int64_t *bias, int16_t *output,
                                       int batch, int in_ch, int in_len, int depth_mult,
                                       int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                                       int32_t in_zp, int32_t filt_zp,
                                       const float *scale, const int16_t *lut, int32_t out_zp,
                                       void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                                       void *acc_scratch, size_t acc_scratch_bytes,
                                       int32_t out_min PIE_NCL_S16_MIN, int32_t out_max PIE_NCL_S16_MAX);

int depthwise_conv1d_ncl_s16_fscale_simd(const int16_t *input, const int16_t *filter, const int64_t *bias, int16_t *output,
                                         int batch, int in_ch, int in_len, int depth_mult,
                                         int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                                         int32_t in_zp, int32_t filt_zp,
                                         const float *scale, int32_t out_zp,
                                         void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                                         void *acc_scratch, size_t acc_scratch_bytes,
                                         int32_t out_min PIE_NCL_S16_MIN, int32_t out_max PIE_NCL_S16_MAX);

int depthwise_conv1d_ncl_s16_f32_simd(const int16_t *input, const int16_t *filter, const int64_t *bias, float *output,
                                      int batch, int in_ch, int in_len, int depth_mult,
                                      int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                                      int32_t in_zp, int32_t filt_zp, const float *out_scale,
                                      void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                                      void *acc_scratch, size_t acc_scratch_bytes);

int depthwise_conv1d_ncl_s16_dq_simd(const int16_t *input, const int16_t *filter, const int64_t *bias, float *output,
                                     int batch, int in_ch, int in_len, int depth_mult,
                                     int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                                     int32_t in_zp, int32_t filt_zp,
                                     const int32_t *out_mult, const int32_t *out_shift, int32_t out_zp, float y_scale,
                                     void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                                     void *acc_scratch, size_t acc_scratch_bytes,
                                     int32_t out_min PIE_NCL_S16_MIN, int32_t out_max PIE_NCL_S16_MAX);

int depthwise_conv1d_ncl_s16_fscale_dq_simd(const int16_t *input, const int16_t *filter, const int64_t *bias, float *output,
                                            int batch, int in_ch, int in_len, int depth_mult,
                                            int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                                            int32_t in_zp, int32_t filt_zp,
                                            const float *scale, int32_t out_zp, float y_scale,
                                            void *a_scratch, size_t a_scratch_bytes, void *b_scratch, size_t b_scratch_bytes,
                                            void *acc_scratch, size_t acc_scratch_bytes,
                                            int32_t out_min PIE_NCL_S16_MIN, int32_t out_max PIE_NCL_S16_MAX);



int conv1d_ncl_s8_f32_fbias_simd(const int8_t *input, const int8_t *filter, const float *bias, float *output,
                             int batch, int in_len, int in_ch, int out_ch,
                             int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                             bool filter_oc_major, int32_t in_zp, int32_t filt_zp,
                             const float *out_scale,
                             void *a_scratch, size_t a_scratch_bytes,
                             void *b_scratch, size_t b_scratch_bytes,
                             void *acc_scratch, size_t acc_scratch_bytes);

int conv1d_ncl_u8_f32_fbias_simd(const uint8_t *input, const uint8_t *filter, const float *bias, float *output,
                             int batch, int in_len, int in_ch, int out_ch,
                             int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                             bool filter_oc_major, int32_t in_zp, int32_t filt_zp,
                             const float *out_scale,
                             void *a_scratch, size_t a_scratch_bytes,
                             void *b_scratch, size_t b_scratch_bytes,
                             void *acc_scratch, size_t acc_scratch_bytes);

int conv1d_ncl_s16_f32_fbias_simd(const int16_t *input, const int16_t *filter, const float *bias, float *output,
                              int batch, int in_len, int in_ch, int out_ch,
                              int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                              bool filter_oc_major, int32_t in_zp, int32_t filt_zp,
                              const float *out_scale,
                              void *a_scratch, size_t a_scratch_bytes,
                              void *b_scratch, size_t b_scratch_bytes,
                              void *acc_scratch, size_t acc_scratch_bytes);

int depthwise_ncl_conv1d_s8_f32_fbias_simd(const int8_t *input, const int8_t *filter, const float *bias, float *output,
                                       int batch, int in_len, int in_ch, int depth_mult,
                                       int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                                       int32_t in_zp, int32_t filt_zp,
                                       const float *out_scale,
                                       void *a_scratch, size_t a_scratch_bytes,
                                       void *b_scratch, size_t b_scratch_bytes,
                                       void *acc_scratch, size_t acc_scratch_bytes);

int depthwise_ncl_conv1d_u8_f32_fbias_simd(const uint8_t *input, const uint8_t *filter, const float *bias, float *output,
                                       int batch, int in_len, int in_ch, int depth_mult,
                                       int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                                       int32_t in_zp, int32_t filt_zp,
                                       const float *out_scale,
                                       void *a_scratch, size_t a_scratch_bytes,
                                       void *b_scratch, size_t b_scratch_bytes,
                                       void *acc_scratch, size_t acc_scratch_bytes);

int depthwise_ncl_conv1d_s16_f32_fbias_simd(const int16_t *input, const int16_t *filter, const float *bias, float *output,
                                        int batch, int in_len, int in_ch, int depth_mult,
                                        int kernel_size, int stride, int pad_left, int pad_right, int dilation,
                                        int32_t in_zp, int32_t filt_zp,
                                        const float *out_scale,
                                        void *a_scratch, size_t a_scratch_bytes,
                                        void *b_scratch, size_t b_scratch_bytes,
                                        void *acc_scratch, size_t acc_scratch_bytes);
#ifdef __cplusplus
}
#endif

#endif /* ESP32_P4_CONV1D_NCL_SIMD_H */