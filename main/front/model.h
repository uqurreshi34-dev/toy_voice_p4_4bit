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
void op__pre_encode_Unsqueeze_output_0_move(const float* x, float* y);
void op__pre_encode_conv_conv_0_Conv_output_0_chip_Pad3(const float* x, float* y);
void op__pre_encode_conv_conv_0_Conv_output_0_chip_Slice8(const float* x, float* y);
void op__pre_encode_conv_conv_0_Conv_output_0_chip_Slice13(const float* x, float* y);
void op__pre_encode_conv_conv_0_Conv_output_0_chip_Slice18(const float* x, float* y);
void op__pre_encode_conv_conv_0_Conv_output_0_chip_Concat19(const float* in0, const float* in1, const float* in2, float* y);
void op__pre_encode_conv_conv_0_Conv_output_0_chip_t22_move(const float* x, float* y);
void op__pre_encode_conv_conv_0_Conv_output_0_chip_t22_QuantizeLinear(const float* x, int8_t* y);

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
void op__pre_encode_conv_conv_0_Conv_output_0_chip_Conv24_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op__pre_encode_conv_conv_1_Relu_output_0_move(const int8_t* x, int8_t* y);
void op__pre_encode_conv_conv_0_Conv_output_0_chip_t24_chip_relu_DequantizeLinear__sunk(const int8_t* x, float* y);
void op__pre_encode_conv_conv_2_Conv_output_0_chip_Pad30(const float* x, float* y);
void op__pre_encode_conv_conv_2_Conv_output_0_chip_Slice35(const float* x, float* y);
void op__pre_encode_conv_conv_2_Conv_output_0_chip_Slice40(const float* x, float* y);
void op__pre_encode_conv_conv_2_Conv_output_0_chip_Slice45(const float* x, float* y);
void op__pre_encode_conv_conv_2_Conv_output_0_chip_Concat46(const float* in0, const float* in1, const float* in2, float* y);
void op__pre_encode_conv_conv_2_Conv_output_0_chip_t49_move(const float* x, float* y);
void op__pre_encode_conv_conv_2_Conv_output_0_chip_t49_QuantizeLinear(const float* x, int8_t* y);
void op__pre_encode_conv_conv_2_Conv_output_0_chip_Conv51_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op__pre_encode_Transpose_output_0_move(const int8_t* x, int8_t* y);
void op__v_7897_chip_t57_move(const int8_t* x, int8_t* y);
void op__v_7897_chip_t57_quantized_ew(const int8_t* in0, int8_t* out0);
void op__v_7897_chip_Conv59_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y);
void op__v_7897_chip_Transpose60(const int8_t* x, int8_t* y);
void op__pos_enc_Mul_output_0_ew(const int8_t* in0, float* out0);

void run_model(void);

#ifdef __cplusplus
}
#endif
