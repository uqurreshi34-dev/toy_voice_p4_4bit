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
void op_node_flip(const float* x, float* y);
void op_node_Split_732(const float* x, float* out0, float* out1);
void op_split_with_sizes_split_0_QuantizeLinear(const float* x, int8_t* y);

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
void op_mul_quantized_ew(const int8_t* in0, int8_t* out0);
void op_node_conv1d_2_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_slice_3(const int8_t* x, int8_t* y);
void op_node_slice_4(const int8_t* x, int8_t* y);
void op_add_quantized_ew(const int8_t* in0, const int8_t* in1, float* out0, int8_t* out1);
void op_node_conv1d_3_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_mul_1_quantized_ew(const int8_t* in0, int8_t* out0);
void op_node_conv1d_4_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_slice_7(const int8_t* x, int8_t* y);
void op_node_slice_8(const int8_t* x, int8_t* y);
void op_add_2_quantized_ew(const int8_t* in0, const float* in1, float* out0, int8_t* out1);
void op_node_conv1d_5_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_mul_2_quantized_ew(const int8_t* in0, int8_t* out0);
void op_node_conv1d_6_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_slice_11(const int8_t* x, int8_t* y);
void op_node_slice_12(const int8_t* x, int8_t* y);
void op_add_4_quantized_ew(const int8_t* in0, const float* in1, int8_t* out0);
void op_node_conv1d_7_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_mul_3_quantized_ew(const int8_t* in0, int8_t* out0);
void op_node_conv1d_8_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_add_6_quantized_ew(const int8_t* in0, const float* in1, const int8_t* in2, const int8_t* in3, const int8_t* in4, int8_t* out0);
void op_node_conv1d_9_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_sub_ew(const int8_t* in0, const float* in1, float* out0);
void op_node_cat(const float* in0, const float* in1, float* y);
void op_node_flip_1(const float* x, float* y);
void op_node_Split_780(const float* x, float* out0, float* out1);
void op_split_with_sizes_1_split_0_QuantizeLinear(const float* x, int8_t* y);
void op_node_conv1d_10_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_conv1d_11_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_mul_4_quantized_ew(const int8_t* in0, int8_t* out0);
void op_node_conv1d_12_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_slice_17(const int8_t* x, int8_t* y);
void op_node_slice_18(const int8_t* x, int8_t* y);
void op_add_7_quantized_ew(const int8_t* in0, const int8_t* in1, float* out0, int8_t* out1);
void op_node_conv1d_13_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_mul_5_quantized_ew(const int8_t* in0, int8_t* out0);
void op_node_conv1d_14_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_slice_21(const int8_t* x, int8_t* y);
void op_node_slice_22(const int8_t* x, int8_t* y);
void op_add_9_quantized_ew(const int8_t* in0, const float* in1, float* out0, int8_t* out1);
void op_node_conv1d_15_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_mul_6_quantized_ew(const int8_t* in0, int8_t* out0);
void op_node_conv1d_16_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_slice_25(const int8_t* x, int8_t* y);
void op_node_slice_26(const int8_t* x, int8_t* y);
void op_add_11_quantized_ew(const int8_t* in0, const float* in1, int8_t* out0);
void op_node_conv1d_17_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_mul_7_quantized_ew(const int8_t* in0, int8_t* out0);
void op_node_conv1d_18_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_add_13_quantized_ew(const int8_t* in0, const float* in1, const int8_t* in2, const int8_t* in3, const int8_t* in4, int8_t* out0);
void op_node_conv1d_19_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_sub_1_ew(const int8_t* in0, const float* in1, float* out0);
void op_node_cat_1(const float* in0, const float* in1, float* y);
void op_node_flip_2(const float* x, float* y);
void op_node_Split_828(const float* x, float* out0, float* out1);
void op_split_with_sizes_2_split_0_QuantizeLinear(const float* x, int8_t* y);
void op_node_conv1d_20_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_conv1d_21_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_mul_8_quantized_ew(const int8_t* in0, int8_t* out0);
void op_node_conv1d_22_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_slice_31(const int8_t* x, int8_t* y);
void op_node_slice_32(const int8_t* x, int8_t* y);
void op_add_14_quantized_ew(const int8_t* in0, const int8_t* in1, float* out0, int8_t* out1);
void op_node_conv1d_23_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_mul_9_quantized_ew(const int8_t* in0, int8_t* out0);
void op_node_conv1d_24_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_slice_35(const int8_t* x, int8_t* y);
void op_node_slice_36(const int8_t* x, int8_t* y);
void op_add_16_quantized_ew(const int8_t* in0, const float* in1, float* out0, int8_t* out1);
void op_node_conv1d_25_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_mul_10_quantized_ew(const int8_t* in0, int8_t* out0);
void op_node_conv1d_26_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_slice_39(const int8_t* x, int8_t* y);
void op_node_slice_40(const int8_t* x, int8_t* y);
void op_add_18_quantized_ew(const int8_t* in0, const float* in1, int8_t* out0);
void op_node_conv1d_27_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_mul_11_quantized_ew(const int8_t* in0, int8_t* out0);
void op_node_conv1d_28_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_add_20_quantized_ew(const int8_t* in0, const float* in1, const int8_t* in2, const int8_t* in3, const int8_t* in4, int8_t* out0);
void op_node_conv1d_29_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_sub_2_ew(const int8_t* in0, const float* in1, float* out0);
void op_node_cat_2(const float* in0, const float* in1, float* y);
void op_node_flip_3(const float* x, float* y);
void op_node_Split_876(const float* x, float* out0, float* out1);
void op_split_with_sizes_3_split_0_QuantizeLinear(const float* x, int8_t* y);
void op_node_conv1d_30_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_conv1d_31_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_mul_12_quantized_ew(const int8_t* in0, int8_t* out0);
void op_node_conv1d_32_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_slice_45(const int8_t* x, int8_t* y);
void op_node_slice_46(const int8_t* x, int8_t* y);
void op_add_21_quantized_ew(const int8_t* in0, const int8_t* in1, float* out0, int8_t* out1);
void op_node_conv1d_33_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_mul_13_quantized_ew(const int8_t* in0, int8_t* out0);
void op_node_conv1d_34_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_slice_49(const int8_t* x, int8_t* y);
void op_node_slice_50(const int8_t* x, int8_t* y);
void op_add_23_quantized_ew(const int8_t* in0, const float* in1, float* out0, int8_t* out1);
void op_node_conv1d_35_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_mul_14_quantized_ew(const int8_t* in0, int8_t* out0);
void op_node_conv1d_36_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_slice_53(const int8_t* x, int8_t* y);
void op_node_slice_54(const int8_t* x, int8_t* y);
void op_add_25_quantized_ew(const int8_t* in0, const float* in1, int8_t* out0);
void op_node_conv1d_37_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_mul_15_quantized_ew(const int8_t* in0, int8_t* out0);
void op_node_conv1d_38_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_add_27_quantized_ew(const int8_t* in0, const float* in1, const int8_t* in2, const int8_t* in3, const int8_t* in4, int8_t* out0);
void op_node_conv1d_39_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_sub_3_ew(const int8_t* in0, const float* in1, float* out0);
void op_node_cat_3(const float* in0, const float* in1, float* y);
void op_cat_3_QuantizeLinear(const float* x, int8_t* y);
void op_node_conv1d_40_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_conv1d_41_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_permute_move(const int8_t* x, int8_t* y);
void op_slice_57_move(const int8_t* x, int8_t* y);
void op_leaky_relu_1_quantized_ew(const int8_t* in0, float* out0, int8_t* out1);
void op_node_conv1d_42_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_conv1d_43_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_leaky_relu_3_quantized_ew(const int8_t* in0, const float* in1, float* out0, int8_t* out1);
void op_node_conv1d_44_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_conv1d_45_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_leaky_relu_5_quantized_ew(const int8_t* in0, const float* in1, float* out0, int8_t* out1);
void op_node_conv1d_46_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_conv1d_47_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_leaky_relu_7_quantized_ew(const int8_t* in0, const float* in1, int8_t* out0);
void op_node_conv1d_48_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_permute_1_move(const int8_t* x, int8_t* y);
void op_slice_58_move(const int8_t* x, int8_t* y);
void op_leaky_relu_8_quantized_ew(const int8_t* in0, float* out0, int8_t* out1);
void op_node_conv1d_49_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_conv1d_50_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_leaky_relu_10_quantized_ew(const int8_t* in0, const float* in1, float* out0, int8_t* out1);
void op_node_conv1d_51_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_conv1d_52_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_leaky_relu_12_quantized_ew(const int8_t* in0, const float* in1, float* out0, int8_t* out1);
void op_node_conv1d_53_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_conv1d_54_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_leaky_relu_14_ew(const int8_t* in0, const float* in1, float* out0);
void op_node_conv1d_55(const float* x, const float* w, const float* bias, float* y);
void op_permute_2_move(const float* x, float* y);
void op_slice_59_move(const float* x, float* y);
void op_leaky_relu_15_quantized_ew(const float* in0, int8_t* out0);
void op_node_conv1d_56_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_conv1d_62_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_conv1d_68_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_conv1d_57_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_conv1d_63_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_conv1d_69_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_leaky_relu_17_quantized_ew(const int8_t* in0, const float* in1, float* out0, int8_t* out1);
void op_leaky_relu_23_quantized_ew(const int8_t* in0, const float* in1, float* out0, int8_t* out1);
void op_leaky_relu_29_quantized_ew(const int8_t* in0, const float* in1, float* out0, int8_t* out1);
void op_node_conv1d_58_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_conv1d_64_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_conv1d_70_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_conv1d_59_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_conv1d_65_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_conv1d_71_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_leaky_relu_19_quantized_ew(const int8_t* in0, const float* in1, float* out0, int8_t* out1);
void op_leaky_relu_25_quantized_ew(const int8_t* in0, const float* in1, float* out0, int8_t* out1);
void op_leaky_relu_31_quantized_ew(const int8_t* in0, const float* in1, float* out0, int8_t* out1);
void op_node_conv1d_60_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_conv1d_66_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_conv1d_72_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_conv1d_61_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_conv1d_67_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_conv1d_73_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_leaky_relu_33_ew(const int8_t* in0, const int8_t* in1, const int8_t* in2, const float* in3, const float* in4, const float* in5, float* out0);
void op_node_conv1d_74(const float* x, const float* w, const float* bias, float* y);
void op_permute_3_move(const float* x, float* y);
void op_slice_60_move(const float* x, float* y);
void op_node_leaky_relu_34(const float* x, float* y);
void op_node_conv1d_75(const float* x, const float* w, const float* bias, float* y);
void op_node_conv1d_81(const float* x, const float* w, const float* bias, float* y);
void op_node_conv1d_87(const float* x, const float* w, const float* bias, float* y);
void op_node_leaky_relu_35(const float* x, float* y);
void op_node_leaky_relu_41(const float* x, float* y);
void op_node_leaky_relu_47(const float* x, float* y);
void op_node_conv1d_76(const float* x, const float* w, const float* bias, float* y);
void op_node_conv1d_82(const float* x, const float* w, const float* bias, float* y);
void op_node_conv1d_88(const float* x, const float* w, const float* bias, float* y);
void op_leaky_relu_48_ew(const float* in0, const float* in1, float* out0, float* out1);
void op_leaky_relu_36_quantized_ew(const float* in0, const float* in1, float* out0, int8_t* out1);
void op_leaky_relu_42_quantized_ew(const float* in0, const float* in1, float* out0, int8_t* out1);
void op_node_conv1d_89(const float* x, const float* w, const float* bias, float* y);
void op_node_conv1d_77_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_conv1d_83_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_leaky_relu_49(const float* x, float* y);
void op_node_conv1d_90(const float* x, const float* w, const float* bias, float* y);
void op_leaky_relu_37_ew(const int8_t* in0, float* out0);
void op_leaky_relu_43_ew(const int8_t* in0, float* out0);
void op_node_conv1d_78(const float* x, const float* w, const float* bias, float* y);
void op_node_conv1d_84(const float* x, const float* w, const float* bias, float* y);
void op_leaky_relu_50_quantized_ew(const float* in0, const float* in1, float* out0, int8_t* out1);
void op_node_conv1d_91_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_leaky_relu_38_quantized_ew(const float* in0, const float* in1, float* out0, int8_t* out1);
void op_leaky_relu_44_quantized_ew(const float* in0, const float* in1, float* out0, int8_t* out1);
void op_node_conv1d_79_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_node_conv1d_85_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op_leaky_relu_51_ew(const int8_t* in0, float* out0);
void op_node_conv1d_92(const float* x, const float* w, const float* bias, float* y);
void op_leaky_relu_39_ew(const int8_t* in0, float* out0);
void op_leaky_relu_45_ew(const int8_t* in0, float* out0);
void op_node_conv1d_80(const float* x, const float* w, const float* bias, float* y);
void op_node_conv1d_86(const float* x, const float* w, const float* bias, float* y);
void op_leaky_relu_52_ew(const float* in0, const float* in1, const float* in2, const float* in3, const float* in4, const float* in5, float* out0);
void op_node_pad_4(const float* x, float* y);
void op_node_conv1d_93(const float* x, const float* w, const float* bias, float* y);
void op_node_view_4(const float* x, float* y);
void op_node_slice_61(const float* x, float* y);
void op_node_slice_62(const float* x, float* y);
void op_node_exp(const float* x, float* y);
void op_node_sin(const float* x, float* y);
void op_node_mul_16(const float* a, float* y);
void op_node_cos(const float* x, float* y);
void op_node_sin_1(const float* x, float* y);
void op_node_mul_17(const float* a, const float* b, float* y);
void op_node_mul_18(const float* a, const float* b, float* y);
void op_node_convolution(const float* x, const float* w, float* y);
void op_node_convolution_1(const float* x, const float* w, float* y);
void op_node_add_56(const float* a, const float* b, float* y);
void op_node_mul_19(const float* a, const float* b, float* y);
void op_view_5_move(const float* x, float* y);
void op_node_convolution_2(const float* x, const float* w, float* y);
void op_node_Conv_948(const float* x, const float* w, float* y);

void run_model(void);

#ifdef __cplusplus
}
#endif
