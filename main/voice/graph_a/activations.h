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

union tensor_union_0 {   // 262144 B, 40 tensors, PSRAM (acc=86)
    float tensor_embedding[1][128][96]; // 49152 B  live[0,4]
    float tensor_mul_2[1][1][128][128]; // 65536 B  live[5,7]
    float tensor_node_mul_3[1][128][96]; // 49152 B  live[8,9]
    int8_t tensor_mul_3_quantized[1][96][128]; // 12288 B  live[10,13]
    int8_t tensor_view_1__s8[1][2][48][128]; // 12288 B  live[14,15]
    int8_t tensor_transpose_1__s8[1][2][128][48]; // 12288 B  live[16,19]
    float tensor_matmul_1[1][2][128][255]; // 261120 B  live[20,22]
    float tensor_view_3[1][2][32768]; // 262144 B  live[23,24]
    float tensor_slice_2[1][2][128][128]; // 131072 B  live[25,26]
    float tensor_masked_fill[1][2][128][128]; // 131072 B  live[27,28]
    float tensor_pad_3[1][2][128][255]; // 261120 B  live[29,31]
    float tensor_pad_4[1][2][32768]; // 262144 B  live[32,33]
    float tensor_matmul_3[1][2][128][48]; // 49152 B  live[34,35]
    float tensor_transpose_6[1][2][48][128]; // 49152 B  live[36,37]
    int8_t tensor_view_7_quantized[1][96][128]; // 12288 B  live[38,39]
    float tensor_add_2[1][96][128]; // 49152 B  live[40,41]
    float tensor_layer_norm[1][128][96]; // 49152 B  live[42,43]
    float tensor_mul_4[1][96][128]; // 49152 B  live[44,45]
    int8_t tensor_conv1d_4_quantized[1][384][128]; // 49152 B  live[46,47]
    float tensor_mul_5[1][384][128]; // 196608 B  live[48,49]
    int8_t tensor_conv1d_5_quantized[1][96][128]; // 12288 B  live[50,51]
    float tensor_mul_6[1][96][128]; // 49152 B  live[52,53]
    float tensor_transpose_9[1][128][96]; // 49152 B  live[54,55]
    float tensor_transpose_10[1][96][128]; // 49152 B  live[56,87]
    float tensor_transpose_17[1][128][96]; // 49152 B  live[88,89]
    float tensor_transpose_18[1][96][128]; // 49152 B  live[90,100]
    float tensor_transpose_19[1][128][96]; // 49152 B  live[101,102]
    float tensor_transpose_20[1][96][128]; // 49152 B  live[103,134]
    float tensor_transpose_27[1][128][96]; // 49152 B  live[135,136]
    float tensor_transpose_28[1][96][128]; // 49152 B  live[137,147]
    float tensor_transpose_29[1][128][96]; // 49152 B  live[148,149]
    float tensor_transpose_30[1][96][128]; // 49152 B  live[150,151]
    float tensor_mul_15[1][96][128]; // 49152 B  live[152,154]
    float tensor_mul_14[1][256][128]; // 131072 B  live[155,157]
    float tensor_transpose_31[1][128][256]; // 131072 B  live[158,159]
    float tensor_transpose_32[1][256][128]; // 131072 B  live[160,161]
    float tensor_conv1d_20[1][256][128]; // 131072 B  live[162,163]
    float tensor_transpose_33[1][128][256]; // 131072 B  live[164,165]
    float tensor_transpose_34[1][256][128]; // 131072 B  live[166,167]
    float tensor_conv1d_21[1][1][128]; // 512 B  live[168,169]
};
extern union tensor_union_0 *tu0;

union tensor_union_1 {   // 262144 B, 52 tensors, PSRAM (acc=112)
    float tensor_Transpose_out0[1][128][1]; // 512 B  live[1,8]
    float tensor_mul_3[1][96][128]; // 49152 B  live[9,40]
    float tensor_transpose_7[1][128][96]; // 49152 B  live[41,42]
    float tensor_transpose_8[1][96][128]; // 49152 B  live[43,53]
    float tensor_layer_norm_1[1][128][96]; // 49152 B  live[55,56]
    int8_t tensor_transpose_10_quantized[1][96][128]; // 12288 B  live[57,60]
    int8_t tensor_view_9__s8[1][2][48][128]; // 12288 B  live[61,62]
    int8_t tensor_transpose_11__s8[1][2][128][48]; // 12288 B  live[63,66]
    float tensor_matmul_5[1][2][128][255]; // 261120 B  live[67,69]
    float tensor_view_11[1][2][32768]; // 262144 B  live[70,71]
    float tensor_slice_5[1][2][128][128]; // 131072 B  live[72,73]
    float tensor_masked_fill_1[1][2][128][128]; // 131072 B  live[74,75]
    float tensor_pad_11[1][2][128][255]; // 261120 B  live[76,78]
    float tensor_pad_12[1][2][32768]; // 262144 B  live[79,80]
    float tensor_matmul_7[1][2][128][48]; // 49152 B  live[81,82]
    float tensor_transpose_16[1][2][48][128]; // 49152 B  live[83,84]
    int8_t tensor_view_15_quantized[1][96][128]; // 12288 B  live[85,86]
    float tensor_add_6[1][96][128]; // 49152 B  live[87,88]
    float tensor_layer_norm_2[1][128][96]; // 49152 B  live[89,90]
    float tensor_mul_7[1][96][128]; // 49152 B  live[91,92]
    int8_t tensor_conv1d_10_quantized[1][384][128]; // 49152 B  live[93,94]
    float tensor_mul_8[1][384][128]; // 196608 B  live[95,96]
    int8_t tensor_conv1d_11_quantized[1][96][128]; // 12288 B  live[97,98]
    float tensor_mul_9[1][96][128]; // 49152 B  live[99,100]
    float tensor_layer_norm_3[1][128][96]; // 49152 B  live[102,103]
    int8_t tensor_transpose_20_quantized[1][96][128]; // 12288 B  live[104,107]
    int8_t tensor_view_17__s8[1][2][48][128]; // 12288 B  live[108,109]
    int8_t tensor_transpose_21__s8[1][2][128][48]; // 12288 B  live[110,113]
    float tensor_matmul_9[1][2][128][255]; // 261120 B  live[114,116]
    float tensor_view_19[1][2][32768]; // 262144 B  live[117,118]
    float tensor_slice_8[1][2][128][128]; // 131072 B  live[119,120]
    float tensor_masked_fill_2[1][2][128][128]; // 131072 B  live[121,122]
    float tensor_pad_19[1][2][128][255]; // 261120 B  live[123,125]
    float tensor_pad_20[1][2][32768]; // 262144 B  live[126,127]
    float tensor_matmul_11[1][2][128][48]; // 49152 B  live[128,129]
    float tensor_transpose_26[1][2][48][128]; // 49152 B  live[130,131]
    int8_t tensor_view_23_quantized[1][96][128]; // 12288 B  live[132,133]
    float tensor_add_10[1][96][128]; // 49152 B  live[134,135]
    float tensor_layer_norm_4[1][128][96]; // 49152 B  live[136,137]
    float tensor_mul_10[1][96][128]; // 49152 B  live[138,139]
    int8_t tensor_conv1d_16_quantized[1][384][128]; // 49152 B  live[140,141]
    float tensor_mul_11[1][384][128]; // 196608 B  live[142,143]
    int8_t tensor_conv1d_17_quantized[1][96][128]; // 12288 B  live[144,145]
    float tensor_mul_12[1][96][128]; // 49152 B  live[146,147]
    float tensor_layer_norm_5[1][128][96]; // 49152 B  live[149,150]
    float tensor_mul_13[1][96][128]; // 49152 B  live[151,153]
    float tensor_conv1d_19[1][256][128]; // 131072 B  live[154,156]
    float tensor_layer_norm_6[1][128][256]; // 131072 B  live[159,160]
    float tensor_mul_16[1][256][128]; // 131072 B  live[161,162]
    float tensor_relu_4[1][256][128]; // 131072 B  live[163,164]
    float tensor_layer_norm_7[1][128][256]; // 131072 B  live[165,166]
    float tensor_mul_17[1][256][128]; // 131072 B  live[167,168]
};
extern union tensor_union_1 *tu1;

union tensor_union_2 {   // 263160 B, 55 tensors, PSRAM (acc=116)
    float tensor_unsqueeze_1[1][1][128][1]; // 512 B  live[2,5]
    float tensor_node_mul_1[1][128][96]; // 49152 B  live[6,8]
    int8_t tensor_conv1d_quantized[1][96][128]; // 12288 B  live[11,16]
    int8_t tensor_transpose_3__s8[1][2][128][48]; // 12288 B  live[17,18]
    float tensor_div[1][2][128][48]; // 49152 B  live[19,21]
    float tensor_pad_1[1][2][128][256]; // 262144 B  live[22,23]
    float tensor_pad_2[1][2][32895]; // 263160 B  live[24,25]
    float tensor_add[1][2][128][128]; // 131072 B  live[26,27]
    float tensor_softmax[1][2][128][128]; // 131072 B  live[28,30]
    float tensor_view_5[1][2][32640]; // 261120 B  live[31,32]
    float tensor_slice_3[1][2][128][255]; // 261120 B  live[33,34]
    float tensor_add_1[1][2][128][48]; // 49152 B  live[35,36]
    float tensor_view_7[1][96][128]; // 49152 B  live[37,38]
    int8_t tensor_conv1d_3_quantized[1][96][128]; // 12288 B  live[39,40]
    int8_t tensor_mul_4_quantized[1][96][128]; // 12288 B  live[45,46]
    float tensor_relu[1][384][128]; // 196608 B  live[47,48]
    int8_t tensor_mul_5_quantized[1][384][128]; // 49152 B  live[49,50]
    float tensor_conv1d_5[1][96][128]; // 49152 B  live[51,52]
    float tensor_add_3[1][96][128]; // 49152 B  live[53,54]
    int8_t tensor_conv1d_6_quantized[1][96][128]; // 12288 B  live[58,63]
    int8_t tensor_transpose_13__s8[1][2][128][48]; // 12288 B  live[64,65]
    float tensor_div_2[1][2][128][48]; // 49152 B  live[66,68]
    float tensor_pad_9[1][2][128][256]; // 262144 B  live[69,70]
    float tensor_pad_10[1][2][32895]; // 263160 B  live[71,72]
    float tensor_add_4[1][2][128][128]; // 131072 B  live[73,74]
    float tensor_softmax_1[1][2][128][128]; // 131072 B  live[75,77]
    float tensor_view_13[1][2][32640]; // 261120 B  live[78,79]
    float tensor_slice_6[1][2][128][255]; // 261120 B  live[80,81]
    float tensor_add_5[1][2][128][48]; // 49152 B  live[82,83]
    float tensor_view_15[1][96][128]; // 49152 B  live[84,85]
    int8_t tensor_conv1d_9_quantized[1][96][128]; // 12288 B  live[86,87]
    int8_t tensor_mul_7_quantized[1][96][128]; // 12288 B  live[92,93]
    float tensor_relu_1[1][384][128]; // 196608 B  live[94,95]
    int8_t tensor_mul_8_quantized[1][384][128]; // 49152 B  live[96,97]
    float tensor_conv1d_11[1][96][128]; // 49152 B  live[98,99]
    float tensor_add_7[1][96][128]; // 49152 B  live[100,101]
    int8_t tensor_conv1d_12_quantized[1][96][128]; // 12288 B  live[105,110]
    int8_t tensor_transpose_23__s8[1][2][128][48]; // 12288 B  live[111,112]
    float tensor_div_4[1][2][128][48]; // 49152 B  live[113,115]
    float tensor_pad_17[1][2][128][256]; // 262144 B  live[116,117]
    float tensor_pad_18[1][2][32895]; // 263160 B  live[118,119]
    float tensor_add_8[1][2][128][128]; // 131072 B  live[120,121]
    float tensor_softmax_2[1][2][128][128]; // 131072 B  live[122,124]
    float tensor_view_21[1][2][32640]; // 261120 B  live[125,126]
    float tensor_slice_9[1][2][128][255]; // 261120 B  live[127,128]
    float tensor_add_9[1][2][128][48]; // 49152 B  live[129,130]
    float tensor_view_23[1][96][128]; // 49152 B  live[131,132]
    int8_t tensor_conv1d_15_quantized[1][96][128]; // 12288 B  live[133,134]
    int8_t tensor_mul_10_quantized[1][96][128]; // 12288 B  live[139,140]
    float tensor_relu_2[1][384][128]; // 196608 B  live[141,142]
    int8_t tensor_mul_11_quantized[1][384][128]; // 49152 B  live[143,144]
    float tensor_conv1d_17[1][96][128]; // 49152 B  live[145,146]
    float tensor_add_11[1][96][128]; // 49152 B  live[147,148]
    float tensor_conv1d_18[1][256][128]; // 131072 B  live[153,155]
    float tensor_relu_3[1][256][128]; // 131072 B  live[156,158]
};
extern union tensor_union_2 *tu2;

union tensor_union_3 {   // 65536 B, 3 tensors, PSRAM (acc=8)
    float tensor_unsqueeze[1][1][1][128]; // 512 B  live[3,5]
    float tensor_eq[1][1][128][128]; // 65536 B  live[7,121]
    float tensor_matmul_10[1][2][128][48]; // 49152 B  live[124,129]
};
extern union tensor_union_3 *tu3;

union tensor_union_4 {   // 49152 B, 9 tensors, SRAM (acc=18)
    float tensor_mul[1][128][96]; // 49152 B  live[4,6]
    int8_t tensor_conv1d_1_quantized[1][96][128]; // 12288 B  live[12,14]
    float tensor_view_1[1][2][48][128]; // 49152 B  live[15,21]
    float tensor_matmul_2[1][2][128][48]; // 49152 B  live[30,35]
    int8_t tensor_conv1d_7_quantized[1][96][128]; // 12288 B  live[59,61]
    float tensor_view_9[1][2][48][128]; // 49152 B  live[62,68]
    float tensor_matmul_6[1][2][128][48]; // 49152 B  live[77,82]
    int8_t tensor_conv1d_13_quantized[1][96][128]; // 12288 B  live[106,108]
    float tensor_view_17[1][2][48][128]; // 49152 B  live[109,115]
};
extern union tensor_union_4 *tu4;

union tensor_union_5 {   // 49152 B, 6 tensors, SRAM (acc=12)
    int8_t tensor_conv1d_2_quantized[1][96][128]; // 12288 B  live[13,17]
    float tensor_transpose_3[1][2][128][48]; // 49152 B  live[18,30]
    int8_t tensor_conv1d_8_quantized[1][96][128]; // 12288 B  live[60,64]
    float tensor_transpose_13[1][2][128][48]; // 49152 B  live[65,77]
    int8_t tensor_conv1d_14_quantized[1][96][128]; // 12288 B  live[107,111]
    float tensor_transpose_23[1][2][128][48]; // 49152 B  live[112,124]
};
extern union tensor_union_5 *tu5;

union tensor_union_6 {   // 131072 B, 3 tensors, PSRAM (acc=6)
    float tensor_matmul[1][2][128][128]; // 131072 B  live[21,26]
    float tensor_matmul_4[1][2][128][128]; // 131072 B  live[68,73]
    float tensor_matmul_8[1][2][128][128]; // 131072 B  live[115,120]
};
extern union tensor_union_6 *tu6;

// persistent / standalone buffers (live: produced or graph I/O)
extern int64_t (*tensor_x_ids_p)[128]; // 1024 B PSRAM
extern float (*tensor_x_mask_p)[1][128]; // 512 B PSRAM
extern float (*tensor_m_p_p)[128][128]; // 65536 B PSRAM
extern float (*tensor_logs_p_p)[128][128]; // 65536 B PSRAM
extern float (*tensor_logw_p)[1][128]; // 512 B PSRAM
#define tensor_x_ids (*tensor_x_ids_p)
#define tensor_x_mask (*tensor_x_mask_p)
#define tensor_m_p (*tensor_m_p_p)
#define tensor_logs_p (*tensor_logs_p_p)
#define tensor_logw (*tensor_logw_p)

// -------------------------------------------------------------
// dead: produced and consumed by nothing (inert)
// kept commented for auditability; not referenced by run_model. Safe to delete.
// -------------------------------------------------------------
// static float tensor_view[1][2][48][128];
// static float tensor_view_2[1][2][48][128];
// static float tensor_transpose_1[1][2][128][48];
// static float tensor_view_4[1][2][129][255];
// static float tensor_slice_1[1][2][128][255];
// static float tensor_view_6[1][2][128][256];
// static float tensor_conv1d_3[1][96][128];
// static float tensor_conv1d_4[1][384][128];
// static float tensor_view_8[1][2][48][128];
// static float tensor_view_10[1][2][48][128];
// static float tensor_transpose_11[1][2][128][48];
// static float tensor_view_12[1][2][129][255];
// static float tensor_slice_4[1][2][128][255];
// static float tensor_view_14[1][2][128][256];
// static float tensor_conv1d_9[1][96][128];
// static float tensor_conv1d_10[1][384][128];
// static float tensor_view_16[1][2][48][128];
// static float tensor_view_18[1][2][48][128];
// static float tensor_transpose_21[1][2][128][48];
// static float tensor_view_20[1][2][129][255];
// static float tensor_slice_7[1][2][128][255];
// static float tensor_view_22[1][2][128][256];
// static float tensor_conv1d_15[1][96][128];
// static float tensor_conv1d_16[1][384][128];

// access macros -> tuN->member (real typed arrays)
#define tensor_embedding (tu0->tensor_embedding)
#define tensor_mul_2 (tu0->tensor_mul_2)
#define tensor_node_mul_3 (tu0->tensor_node_mul_3)
#define tensor_mul_3_quantized (tu0->tensor_mul_3_quantized)
#define tensor_view_1__s8 (tu0->tensor_view_1__s8)
#define tensor_transpose_1__s8 (tu0->tensor_transpose_1__s8)
#define tensor_matmul_1 (tu0->tensor_matmul_1)
#define tensor_view_3 (tu0->tensor_view_3)
#define tensor_slice_2 (tu0->tensor_slice_2)
#define tensor_masked_fill (tu0->tensor_masked_fill)
#define tensor_pad_3 (tu0->tensor_pad_3)
#define tensor_pad_4 (tu0->tensor_pad_4)
#define tensor_matmul_3 (tu0->tensor_matmul_3)
#define tensor_transpose_6 (tu0->tensor_transpose_6)
#define tensor_view_7_quantized (tu0->tensor_view_7_quantized)
#define tensor_add_2 (tu0->tensor_add_2)
#define tensor_layer_norm (tu0->tensor_layer_norm)
#define tensor_mul_4 (tu0->tensor_mul_4)
#define tensor_conv1d_4_quantized (tu0->tensor_conv1d_4_quantized)
#define tensor_mul_5 (tu0->tensor_mul_5)
#define tensor_conv1d_5_quantized (tu0->tensor_conv1d_5_quantized)
#define tensor_mul_6 (tu0->tensor_mul_6)
#define tensor_transpose_9 (tu0->tensor_transpose_9)
#define tensor_transpose_10 (tu0->tensor_transpose_10)
#define tensor_transpose_17 (tu0->tensor_transpose_17)
#define tensor_transpose_18 (tu0->tensor_transpose_18)
#define tensor_transpose_19 (tu0->tensor_transpose_19)
#define tensor_transpose_20 (tu0->tensor_transpose_20)
#define tensor_transpose_27 (tu0->tensor_transpose_27)
#define tensor_transpose_28 (tu0->tensor_transpose_28)
#define tensor_transpose_29 (tu0->tensor_transpose_29)
#define tensor_transpose_30 (tu0->tensor_transpose_30)
#define tensor_mul_15 (tu0->tensor_mul_15)
#define tensor_mul_14 (tu0->tensor_mul_14)
#define tensor_transpose_31 (tu0->tensor_transpose_31)
#define tensor_transpose_32 (tu0->tensor_transpose_32)
#define tensor_conv1d_20 (tu0->tensor_conv1d_20)
#define tensor_transpose_33 (tu0->tensor_transpose_33)
#define tensor_transpose_34 (tu0->tensor_transpose_34)
#define tensor_conv1d_21 (tu0->tensor_conv1d_21)
#define tensor_Transpose_out0 (tu1->tensor_Transpose_out0)
#define tensor_mul_3 (tu1->tensor_mul_3)
#define tensor_transpose_7 (tu1->tensor_transpose_7)
#define tensor_transpose_8 (tu1->tensor_transpose_8)
#define tensor_layer_norm_1 (tu1->tensor_layer_norm_1)
#define tensor_transpose_10_quantized (tu1->tensor_transpose_10_quantized)
#define tensor_view_9__s8 (tu1->tensor_view_9__s8)
#define tensor_transpose_11__s8 (tu1->tensor_transpose_11__s8)
#define tensor_matmul_5 (tu1->tensor_matmul_5)
#define tensor_view_11 (tu1->tensor_view_11)
#define tensor_slice_5 (tu1->tensor_slice_5)
#define tensor_masked_fill_1 (tu1->tensor_masked_fill_1)
#define tensor_pad_11 (tu1->tensor_pad_11)
#define tensor_pad_12 (tu1->tensor_pad_12)
#define tensor_matmul_7 (tu1->tensor_matmul_7)
#define tensor_transpose_16 (tu1->tensor_transpose_16)
#define tensor_view_15_quantized (tu1->tensor_view_15_quantized)
#define tensor_add_6 (tu1->tensor_add_6)
#define tensor_layer_norm_2 (tu1->tensor_layer_norm_2)
#define tensor_mul_7 (tu1->tensor_mul_7)
#define tensor_conv1d_10_quantized (tu1->tensor_conv1d_10_quantized)
#define tensor_mul_8 (tu1->tensor_mul_8)
#define tensor_conv1d_11_quantized (tu1->tensor_conv1d_11_quantized)
#define tensor_mul_9 (tu1->tensor_mul_9)
#define tensor_layer_norm_3 (tu1->tensor_layer_norm_3)
#define tensor_transpose_20_quantized (tu1->tensor_transpose_20_quantized)
#define tensor_view_17__s8 (tu1->tensor_view_17__s8)
#define tensor_transpose_21__s8 (tu1->tensor_transpose_21__s8)
#define tensor_matmul_9 (tu1->tensor_matmul_9)
#define tensor_view_19 (tu1->tensor_view_19)
#define tensor_slice_8 (tu1->tensor_slice_8)
#define tensor_masked_fill_2 (tu1->tensor_masked_fill_2)
#define tensor_pad_19 (tu1->tensor_pad_19)
#define tensor_pad_20 (tu1->tensor_pad_20)
#define tensor_matmul_11 (tu1->tensor_matmul_11)
#define tensor_transpose_26 (tu1->tensor_transpose_26)
#define tensor_view_23_quantized (tu1->tensor_view_23_quantized)
#define tensor_add_10 (tu1->tensor_add_10)
#define tensor_layer_norm_4 (tu1->tensor_layer_norm_4)
#define tensor_mul_10 (tu1->tensor_mul_10)
#define tensor_conv1d_16_quantized (tu1->tensor_conv1d_16_quantized)
#define tensor_mul_11 (tu1->tensor_mul_11)
#define tensor_conv1d_17_quantized (tu1->tensor_conv1d_17_quantized)
#define tensor_mul_12 (tu1->tensor_mul_12)
#define tensor_layer_norm_5 (tu1->tensor_layer_norm_5)
#define tensor_mul_13 (tu1->tensor_mul_13)
#define tensor_conv1d_19 (tu1->tensor_conv1d_19)
#define tensor_layer_norm_6 (tu1->tensor_layer_norm_6)
#define tensor_mul_16 (tu1->tensor_mul_16)
#define tensor_relu_4 (tu1->tensor_relu_4)
#define tensor_layer_norm_7 (tu1->tensor_layer_norm_7)
#define tensor_mul_17 (tu1->tensor_mul_17)
#define tensor_unsqueeze_1 (tu2->tensor_unsqueeze_1)
#define tensor_node_mul_1 (tu2->tensor_node_mul_1)
#define tensor_conv1d_quantized (tu2->tensor_conv1d_quantized)
#define tensor_transpose_3__s8 (tu2->tensor_transpose_3__s8)
#define tensor_div (tu2->tensor_div)
#define tensor_pad_1 (tu2->tensor_pad_1)
#define tensor_pad_2 (tu2->tensor_pad_2)
#define tensor_add (tu2->tensor_add)
#define tensor_softmax (tu2->tensor_softmax)
#define tensor_view_5 (tu2->tensor_view_5)
#define tensor_slice_3 (tu2->tensor_slice_3)
#define tensor_add_1 (tu2->tensor_add_1)
#define tensor_view_7 (tu2->tensor_view_7)
#define tensor_conv1d_3_quantized (tu2->tensor_conv1d_3_quantized)
#define tensor_mul_4_quantized (tu2->tensor_mul_4_quantized)
#define tensor_relu (tu2->tensor_relu)
#define tensor_mul_5_quantized (tu2->tensor_mul_5_quantized)
#define tensor_conv1d_5 (tu2->tensor_conv1d_5)
#define tensor_add_3 (tu2->tensor_add_3)
#define tensor_conv1d_6_quantized (tu2->tensor_conv1d_6_quantized)
#define tensor_transpose_13__s8 (tu2->tensor_transpose_13__s8)
#define tensor_div_2 (tu2->tensor_div_2)
#define tensor_pad_9 (tu2->tensor_pad_9)
#define tensor_pad_10 (tu2->tensor_pad_10)
#define tensor_add_4 (tu2->tensor_add_4)
#define tensor_softmax_1 (tu2->tensor_softmax_1)
#define tensor_view_13 (tu2->tensor_view_13)
#define tensor_slice_6 (tu2->tensor_slice_6)
#define tensor_add_5 (tu2->tensor_add_5)
#define tensor_view_15 (tu2->tensor_view_15)
#define tensor_conv1d_9_quantized (tu2->tensor_conv1d_9_quantized)
#define tensor_mul_7_quantized (tu2->tensor_mul_7_quantized)
#define tensor_relu_1 (tu2->tensor_relu_1)
#define tensor_mul_8_quantized (tu2->tensor_mul_8_quantized)
#define tensor_conv1d_11 (tu2->tensor_conv1d_11)
#define tensor_add_7 (tu2->tensor_add_7)
#define tensor_conv1d_12_quantized (tu2->tensor_conv1d_12_quantized)
#define tensor_transpose_23__s8 (tu2->tensor_transpose_23__s8)
#define tensor_div_4 (tu2->tensor_div_4)
#define tensor_pad_17 (tu2->tensor_pad_17)
#define tensor_pad_18 (tu2->tensor_pad_18)
#define tensor_add_8 (tu2->tensor_add_8)
#define tensor_softmax_2 (tu2->tensor_softmax_2)
#define tensor_view_21 (tu2->tensor_view_21)
#define tensor_slice_9 (tu2->tensor_slice_9)
#define tensor_add_9 (tu2->tensor_add_9)
#define tensor_view_23 (tu2->tensor_view_23)
#define tensor_conv1d_15_quantized (tu2->tensor_conv1d_15_quantized)
#define tensor_mul_10_quantized (tu2->tensor_mul_10_quantized)
#define tensor_relu_2 (tu2->tensor_relu_2)
#define tensor_mul_11_quantized (tu2->tensor_mul_11_quantized)
#define tensor_conv1d_17 (tu2->tensor_conv1d_17)
#define tensor_add_11 (tu2->tensor_add_11)
#define tensor_conv1d_18 (tu2->tensor_conv1d_18)
#define tensor_relu_3 (tu2->tensor_relu_3)
#define tensor_unsqueeze (tu3->tensor_unsqueeze)
#define tensor_eq (tu3->tensor_eq)
#define tensor_matmul_10 (tu3->tensor_matmul_10)
#define tensor_mul (tu4->tensor_mul)
#define tensor_conv1d_1_quantized (tu4->tensor_conv1d_1_quantized)
#define tensor_view_1 (tu4->tensor_view_1)
#define tensor_matmul_2 (tu4->tensor_matmul_2)
#define tensor_conv1d_7_quantized (tu4->tensor_conv1d_7_quantized)
#define tensor_view_9 (tu4->tensor_view_9)
#define tensor_matmul_6 (tu4->tensor_matmul_6)
#define tensor_conv1d_13_quantized (tu4->tensor_conv1d_13_quantized)
#define tensor_view_17 (tu4->tensor_view_17)
#define tensor_conv1d_2_quantized (tu5->tensor_conv1d_2_quantized)
#define tensor_transpose_3 (tu5->tensor_transpose_3)
#define tensor_conv1d_8_quantized (tu5->tensor_conv1d_8_quantized)
#define tensor_transpose_13 (tu5->tensor_transpose_13)
#define tensor_conv1d_14_quantized (tu5->tensor_conv1d_14_quantized)
#define tensor_transpose_23 (tu5->tensor_transpose_23)
#define tensor_matmul (tu6->tensor_matmul)
#define tensor_matmul_4 (tu6->tensor_matmul_4)
#define tensor_matmul_8 (tu6->tensor_matmul_8)

int activations_init(void);
void activations_free(void);

#ifdef __cplusplus
}
#endif
