// Auto-generated model header. Do not edit.
#pragma once
#include <stdint.h>
#include <math.h>
#include "weights.h"
#include "activations.h"

// target: esp32p4  layout: nhwc
#include "esp32_p4_conv1d_ncl_simd.h"
#ifdef __cplusplus
extern "C" {
#endif

#include <string.h>
void op_node_embedding(const float* data, const int64_t* idx, float* y);
void op_Transpose(const float* x, float* y);
void op_node_unsqueeze_1(const float* x, float* y);
void op_node_unsqueeze(const float* x, float* y);
void op_node_mul(const float* a, float* y);
void op_node_mul_2(const float* a, const float* b, float* y);
void op_node_mul_1(const float* a, const float* b, float* y);
void op_node_eq(const float* a, float* y);
void op_node_mul_3(const float* a, const float* b, float* y);
void op_Transpose_token_1(const float* x, float* y);
void op_mul_3_QuantizeLinear(const float* x, int8_t* y);

// --- TFLite integer requant (matches esp-nn / onnxruntime) ---
// value = SaturatingRoundingDoublingHighMul(acc, mult) then rounding-shift by `shift`.
#ifndef _TFLM_REQUANT_DEFINED
#define _TFLM_REQUANT_DEFINED
static inline int _tflm_srdhm(int a, int b){
    long long ab=(long long)a*(long long)b;
    long long nudge = (ab>=0)? (1<<30) : (1-(1<<30));
    int result=(int)((ab+nudge)/(1LL<<31));
    return result;
}
static inline int _tflm_rounding_shift(int x, int shift){
    // shift is the number of right-shifts (>=0). Rounding to nearest, half away from zero.
    if(shift<=0) return x << (-shift);
    int rem_mask=(1<<shift)-1;
    int rem = x & rem_mask;
    int threshold = (rem_mask>>1) + ((x<0)?1:0);
    int res = (x>>shift) + ((rem>threshold)?1:0);
    return res;
}
static inline int _tflm_requant(int acc, int mult, int shift){
    // Our _tflm_mult_shift returns (mult,shift) with M = mult * 2^(shift-31).
    // Then acc*M = srdhm(acc,mult) * 2^shift.  srdhm already does the /2^31.
    // shift is typically <=0 (M<1), so we RIGHT-shift by (-shift).
    int high = _tflm_srdhm(acc, mult);
    return _tflm_rounding_shift(high, -shift);
}
#endif


// --- conv1d_s8 return-code check ---
// The SIMD kernel reports eligibility/argument failures through its return value.
// Silently ignoring it means a layer that the library refused leaves its output
// buffer untouched (stale arena data), which looks like a numerical bug much later.
#ifndef CONV1D_S8_CHECK
#define CONV1D_S8_CHECK 1
#endif
#if CONV1D_S8_CHECK
  #if defined(ARDUINO)
    #define CONV1D_S8_FAIL(nm) Serial.printf("conv1d_s8 failed: %s\n", (nm))
  #else
    #include <stdio.h>
    #define CONV1D_S8_FAIL(nm) printf("conv1d_s8 failed: %s\n", (nm))
  #endif
#else
  #define CONV1D_S8_FAIL(nm)
#endif


// --- Conv1D requant: FLOAT per-channel multiplier  [--requant float] ---
// round-half-away-from-zero, which is what onnxruntime does, so this is the form
// the ORT comparison is run against. The only path in this build.

// ESP32-P4 SIMD library scratch (a / b / acc), shared by every conv call.
// Documented minima are 64 / 304 / 80 bytes, 16-byte aligned, in SRAM.
#ifndef P4_SCRATCH_BYTES
#define P4_SCRATCH_BYTES 4096
#endif
extern uint8_t p4_scr_a[P4_SCRATCH_BYTES];
extern uint8_t p4_scr_b[P4_SCRATCH_BYTES];
extern uint8_t p4_scr_acc[P4_SCRATCH_BYTES];
void op_node_conv1d_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_conv1d_1_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_conv1d_2_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_view_1(const int8_t* x, int8_t* y);
void op_conv1d_1_DequantizeLinear__sunk(const int8_t* x, float* y);
void op_transpose_1_move(const int8_t* x, int8_t* y);
void op_transpose_3_move(const int8_t* x, int8_t* y);
void op_conv1d_2_DequantizeLinear__sunk(const int8_t* x, float* y);
void op_div_ew(const int8_t* in0, float* out0);
void op_node_matmul_1(const float* A, const float* B, float* Y);
void op_node_matmul(const float* A, const float* B, float* Y);
void op_node_pad_1(const float* x, float* y);
void op_node_view_3(const float* x, float* y);
void op_node_pad_2(const float* x, float* y);
void op_slice_2_move(const float* x, float* y);
void op_node_add(const float* a, const float* b, float* y);
void op_node_masked_fill(const float* c, const float* v, float* y);
void op_node_softmax(const float* x, float* y);
void op_node_pad_3(const float* x, float* y);
void op_node_matmul_2(const float* A, const float* B, float* Y);
void op_node_view_5(const float* x, float* y);
void op_node_pad_4(const float* x, float* y);
void op_slice_3_move(const float* x, float* y);
void op_node_matmul_3(const float* A, const float* B, float* Y);
void op_node_add_1(const float* a, const float* b, float* y);
void op_node_transpose_6(const float* x, float* y);
void op_node_view_7(const float* x, float* y);
void op_view_7_QuantizeLinear(const float* x, int8_t* y);
void op_node_conv1d_3_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_add_2_ew(const int8_t* in0, const float* in1, float* out0);
void op_node_transpose_7(const float* x, float* y);
void op_node_layer_norm(const float* x, float* y);
void op_node_transpose_8(const float* x, float* y);
void op_node_mul_4(const float* a, const float* b, float* y);
void op_mul_4_QuantizeLinear(const float* x, int8_t* y);
void op_node_conv1d_4_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_relu_ew(const int8_t* in0, float* out0);
void op_node_mul_5(const float* a, const float* b, float* y);
void op_mul_5_QuantizeLinear(const float* x, int8_t* y);
void op_node_conv1d_5_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_conv1d_5_DequantizeLinear(const int8_t* x, float* y);
void op_node_mul_6(const float* a, const float* b, float* y);
void op_node_add_3(const float* a, const float* b, float* y);
void op_node_transpose_9(const float* x, float* y);
void op_node_layer_norm_1(const float* x, float* y);
void op_node_transpose_10(const float* x, float* y);
void op_transpose_10_QuantizeLinear(const float* x, int8_t* y);
void op_node_conv1d_6_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_conv1d_7_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_conv1d_8_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_view_9(const int8_t* x, int8_t* y);
void op_conv1d_7_DequantizeLinear__sunk(const int8_t* x, float* y);
void op_transpose_11_move(const int8_t* x, int8_t* y);
void op_transpose_13_move(const int8_t* x, int8_t* y);
void op_conv1d_8_DequantizeLinear__sunk(const int8_t* x, float* y);
void op_div_2_ew(const int8_t* in0, float* out0);
void op_node_matmul_5(const float* A, const float* B, float* Y);
void op_node_matmul_4(const float* A, const float* B, float* Y);
void op_node_pad_9(const float* x, float* y);
void op_node_view_11(const float* x, float* y);
void op_node_pad_10(const float* x, float* y);
void op_slice_5_move(const float* x, float* y);
void op_node_add_4(const float* a, const float* b, float* y);
void op_node_masked_fill_1(const float* c, const float* v, float* y);
void op_node_softmax_1(const float* x, float* y);
void op_node_pad_11(const float* x, float* y);
void op_node_matmul_6(const float* A, const float* B, float* Y);
void op_node_view_13(const float* x, float* y);
void op_node_pad_12(const float* x, float* y);
void op_slice_6_move(const float* x, float* y);
void op_node_matmul_7(const float* A, const float* B, float* Y);
void op_node_add_5(const float* a, const float* b, float* y);
void op_node_transpose_16(const float* x, float* y);
void op_node_view_15(const float* x, float* y);
void op_view_15_QuantizeLinear(const float* x, int8_t* y);
void op_node_conv1d_9_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_add_6_ew(const int8_t* in0, const float* in1, float* out0);
void op_node_transpose_17(const float* x, float* y);
void op_node_layer_norm_2(const float* x, float* y);
void op_node_transpose_18(const float* x, float* y);
void op_node_mul_7(const float* a, const float* b, float* y);
void op_mul_7_QuantizeLinear(const float* x, int8_t* y);
void op_node_conv1d_10_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_relu_1_ew(const int8_t* in0, float* out0);
void op_node_mul_8(const float* a, const float* b, float* y);
void op_mul_8_QuantizeLinear(const float* x, int8_t* y);
void op_node_conv1d_11_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_conv1d_11_DequantizeLinear(const int8_t* x, float* y);
void op_node_mul_9(const float* a, const float* b, float* y);
void op_node_add_7(const float* a, const float* b, float* y);
void op_node_transpose_19(const float* x, float* y);
void op_node_layer_norm_3(const float* x, float* y);
void op_node_transpose_20(const float* x, float* y);
void op_transpose_20_QuantizeLinear(const float* x, int8_t* y);
void op_node_conv1d_12_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_conv1d_13_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_conv1d_14_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_view_17(const int8_t* x, int8_t* y);
void op_conv1d_13_DequantizeLinear__sunk(const int8_t* x, float* y);
void op_transpose_21_move(const int8_t* x, int8_t* y);
void op_transpose_23_move(const int8_t* x, int8_t* y);
void op_conv1d_14_DequantizeLinear__sunk(const int8_t* x, float* y);
void op_div_4_ew(const int8_t* in0, float* out0);
void op_node_matmul_9(const float* A, const float* B, float* Y);
void op_node_matmul_8(const float* A, const float* B, float* Y);
void op_node_pad_17(const float* x, float* y);
void op_node_view_19(const float* x, float* y);
void op_node_pad_18(const float* x, float* y);
void op_slice_8_move(const float* x, float* y);
void op_node_add_8(const float* a, const float* b, float* y);
void op_node_masked_fill_2(const float* c, const float* v, float* y);
void op_node_softmax_2(const float* x, float* y);
void op_node_pad_19(const float* x, float* y);
void op_node_matmul_10(const float* A, const float* B, float* Y);
void op_node_view_21(const float* x, float* y);
void op_node_pad_20(const float* x, float* y);
void op_slice_9_move(const float* x, float* y);
void op_node_matmul_11(const float* A, const float* B, float* Y);
void op_node_add_9(const float* a, const float* b, float* y);
void op_node_transpose_26(const float* x, float* y);
void op_node_view_23(const float* x, float* y);
void op_view_23_QuantizeLinear(const float* x, int8_t* y);
void op_node_conv1d_15_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_add_10_ew(const int8_t* in0, const float* in1, float* out0);
void op_node_transpose_27(const float* x, float* y);
void op_node_layer_norm_4(const float* x, float* y);
void op_node_transpose_28(const float* x, float* y);
void op_node_mul_10(const float* a, const float* b, float* y);
void op_mul_10_QuantizeLinear(const float* x, int8_t* y);
void op_node_conv1d_16_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_relu_2_ew(const int8_t* in0, float* out0);
void op_node_mul_11(const float* a, const float* b, float* y);
void op_mul_11_QuantizeLinear(const float* x, int8_t* y);
void op_node_conv1d_17_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_conv1d_17_DequantizeLinear(const int8_t* x, float* y);
void op_node_mul_12(const float* a, const float* b, float* y);
void op_node_add_11(const float* a, const float* b, float* y);
void op_node_transpose_29(const float* x, float* y);
void op_node_layer_norm_5(const float* x, float* y);
void op_node_transpose_30(const float* x, float* y);
void op_node_mul_13(const float* a, const float* b, float* y);
void op_node_mul_15(const float* a, const float* b, float* y);
void op_node_conv1d_18(const float* x, const float* w, const float* bias, float* y);
void op_node_conv1d_19(const float* x, const float* w, const float* bias, float* y);
void op_node_mul_14(const float* a, const float* b, float* y);
void op_node_relu_3(const float* x, float* y);
void op_node_Split_295(const float* x, float* out0, float* out1);
void op_node_transpose_31(const float* x, float* y);
void op_node_layer_norm_6(const float* x, float* y);
void op_node_transpose_32(const float* x, float* y);
void op_node_mul_16(const float* a, const float* b, float* y);
void op_node_conv1d_20(const float* x, const float* w, const float* bias, float* y);
void op_node_relu_4(const float* x, float* y);
void op_node_transpose_33(const float* x, float* y);
void op_node_layer_norm_7(const float* x, float* y);
void op_node_transpose_34(const float* x, float* y);
void op_node_mul_17(const float* a, const float* b, float* y);
void op_node_conv1d_21(const float* x, const float* w, const float* bias, float* y);
void op_node_mul_18(const float* a, const float* b, float* y);

void run_model(void);

#ifdef __cplusplus
}
#endif
