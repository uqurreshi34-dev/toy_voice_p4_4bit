// Auto-generated activation arena (int8 NHWC). Do not edit.
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include "esp_heap_caps.h"
// Hybrid arena: hot/priority unions in INTERNAL SRAM (fast), rest in PSRAM.
// SRAM budget = 131072 B, priority = hot.
#define ARENA_ALLOC_SRAM(sz)  heap_caps_malloc((sz), MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)
#define ARENA_ALLOC_PSRAM(sz) heap_caps_malloc((sz), MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT)
#define ARENA_FREE(p) heap_caps_free((p))

union tensor_union_0 {   // 1351680 B, 10 tensors, PSRAM (acc=20)
    float tensor__pre_encode_Unsqueeze_output_0[1][1][64][80]; // 20480 B  live[0,1]
    float tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t8[1][1][64][40]; // 10240 B  live[2,5]
    float tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t22[40][3][64]; // 30720 B  live[6,7]
    int8_t tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t24_quantized[40][176][32]; // 225280 B  live[8,9]
    float tensor__pre_encode_conv_conv_1_Relu_output_0[1][176][32][40]; // 901120 B  live[10,11]
    float tensor__pre_encode_conv_conv_2_Conv_output_0_chip_t35[1][176][32][20]; // 450560 B  live[12,15]
    float tensor__pre_encode_conv_conv_2_Conv_output_0_chip_t49[20][528][32]; // 1351680 B  live[16,17]
    int8_t tensor__pre_encode_conv_conv_2_Conv_output_0_chip_t51_quantized[20][176][16]; // 56320 B  live[18,19]
    int8_t tensor__v_7897_chip_t57__s8[1][3520][16]; // 56320 B  live[20,21]
    int8_t tensor__v_7897_chip_t59_quantized[1][176][16]; // 2816 B  live[22,23]
};
extern union tensor_union_0 *tu0;

union tensor_union_1 {   // 1351680 B, 10 tensors, PSRAM (acc=24)
    float tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t3[1][1][64][82]; // 20992 B  live[1,4]
    float tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t19[1][3][64][40]; // 30720 B  live[5,6]
    int8_t tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t22_quantized[40][3][64]; // 7680 B  live[7,8]
    int8_t tensor__pre_encode_conv_conv_1_Relu_output_0__s8[1][176][32][40]; // 225280 B  live[9,10]
    float tensor__pre_encode_conv_conv_2_Conv_output_0_chip_t30[1][176][32][42]; // 946176 B  live[11,14]
    float tensor__pre_encode_conv_conv_2_Conv_output_0_chip_t46[1][528][32][20]; // 1351680 B  live[15,16]
    int8_t tensor__pre_encode_conv_conv_2_Conv_output_0_chip_t49_quantized[20][528][32]; // 337920 B  live[17,18]
    int8_t tensor__pre_encode_Transpose_output_0__s8[1][16][176][20]; // 56320 B  live[19,20]
    int8_t tensor__v_7897_chip_t57_quantized[1][3520][16]; // 56320 B  live[21,22]
    int8_t tensor__v_7897_chip_t60__s8[1][16][176]; // 2816 B  live[23,24]
};
extern union tensor_union_1 *tu1;

union tensor_union_2 {   // 450560 B, 2 tensors, PSRAM (acc=4)
    float tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t13[1][1][64][40]; // 10240 B  live[3,5]
    float tensor__pre_encode_conv_conv_2_Conv_output_0_chip_t40[1][176][32][20]; // 450560 B  live[13,15]
};
extern union tensor_union_2 *tu2;

union tensor_union_3 {   // 450560 B, 2 tensors, PSRAM (acc=4)
    float tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t18[1][1][64][40]; // 10240 B  live[4,5]
    float tensor__pre_encode_conv_conv_2_Conv_output_0_chip_t45[1][176][32][20]; // 450560 B  live[14,15]
};
extern union tensor_union_3 *tu3;

// persistent / standalone buffers (live: produced or graph I/O)
extern float (*tensor_audio_signal_p)[80][64]; // 20480 B PSRAM
extern float (*tensor__pos_enc_Mul_output_0_p)[16][176]; // 11264 B PSRAM
#define tensor_audio_signal (*tensor_audio_signal_p)
#define tensor__pos_enc_Mul_output_0 (*tensor__pos_enc_Mul_output_0_p)

// -------------------------------------------------------------
// dead: produced and consumed by nothing (inert)
// kept commented for auditability; not referenced by run_model. Safe to delete.
// -------------------------------------------------------------
// static float tensor__Transpose_output_0[1][64][80];
// static float tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t21[3][64][40];
// static float tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t24[40][176][32];
// static float tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t25[176][32][40];
// static float tensor__pre_encode_conv_conv_2_Conv_output_0_chip_t48[528][32][20];
// static float tensor__pre_encode_conv_conv_2_Conv_output_0_chip_t51[20][176][16];
// static float tensor__pre_encode_conv_conv_2_Conv_output_0_chip_t52[176][16][20];
// static float tensor__pre_encode_conv_conv_1_1_Relu_output_0[1][176][16][20];
// static float tensor__v_2294[1][16][3520];
// static float tensor__v_7897_chip_t57[1][3520][16];
// static float tensor__v_7897_chip_t60[1][16][176];

// access macros -> tuN->member (real typed arrays)
#define tensor__pre_encode_Unsqueeze_output_0 (tu0->tensor__pre_encode_Unsqueeze_output_0)
#define tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t8 (tu0->tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t8)
#define tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t22 (tu0->tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t22)
#define tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t24_quantized (tu0->tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t24_quantized)
#define tensor__pre_encode_conv_conv_1_Relu_output_0 (tu0->tensor__pre_encode_conv_conv_1_Relu_output_0)
#define tensor__pre_encode_conv_conv_2_Conv_output_0_chip_t35 (tu0->tensor__pre_encode_conv_conv_2_Conv_output_0_chip_t35)
#define tensor__pre_encode_conv_conv_2_Conv_output_0_chip_t49 (tu0->tensor__pre_encode_conv_conv_2_Conv_output_0_chip_t49)
#define tensor__pre_encode_conv_conv_2_Conv_output_0_chip_t51_quantized (tu0->tensor__pre_encode_conv_conv_2_Conv_output_0_chip_t51_quantized)
#define tensor__v_7897_chip_t57__s8 (tu0->tensor__v_7897_chip_t57__s8)
#define tensor__v_7897_chip_t59_quantized (tu0->tensor__v_7897_chip_t59_quantized)
#define tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t3 (tu1->tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t3)
#define tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t19 (tu1->tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t19)
#define tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t22_quantized (tu1->tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t22_quantized)
#define tensor__pre_encode_conv_conv_1_Relu_output_0__s8 (tu1->tensor__pre_encode_conv_conv_1_Relu_output_0__s8)
#define tensor__pre_encode_conv_conv_2_Conv_output_0_chip_t30 (tu1->tensor__pre_encode_conv_conv_2_Conv_output_0_chip_t30)
#define tensor__pre_encode_conv_conv_2_Conv_output_0_chip_t46 (tu1->tensor__pre_encode_conv_conv_2_Conv_output_0_chip_t46)
#define tensor__pre_encode_conv_conv_2_Conv_output_0_chip_t49_quantized (tu1->tensor__pre_encode_conv_conv_2_Conv_output_0_chip_t49_quantized)
#define tensor__pre_encode_Transpose_output_0__s8 (tu1->tensor__pre_encode_Transpose_output_0__s8)
#define tensor__v_7897_chip_t57_quantized (tu1->tensor__v_7897_chip_t57_quantized)
#define tensor__v_7897_chip_t60__s8 (tu1->tensor__v_7897_chip_t60__s8)
#define tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t13 (tu2->tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t13)
#define tensor__pre_encode_conv_conv_2_Conv_output_0_chip_t40 (tu2->tensor__pre_encode_conv_conv_2_Conv_output_0_chip_t40)
#define tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t18 (tu3->tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t18)
#define tensor__pre_encode_conv_conv_2_Conv_output_0_chip_t45 (tu3->tensor__pre_encode_conv_conv_2_Conv_output_0_chip_t45)

int activations_init(void);
void activations_free(void);

#ifdef __cplusplus
}
#endif
