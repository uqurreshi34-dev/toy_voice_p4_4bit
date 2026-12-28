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

union tensor_union_0 {   // 442656 B, 72 tensors, PSRAM (acc=160)
    float tensor_flip[1][128][96]; // 49152 B  live[0,1]
    int8_t tensor_split_with_sizes_split_0_quantized[1][64][96]; // 6144 B  live[2,3]
    int8_t tensor_conv1d_1_quantized[1][192][96]; // 18432 B  live[4,5]
    int8_t tensor_conv1d_2_quantized[1][192][96]; // 18432 B  live[6,8]
    float tensor_add[1][96][96]; // 36864 B  live[9,15]
    int8_t tensor_conv1d_5_quantized[1][192][96]; // 18432 B  live[16,17]
    int8_t tensor_conv1d_6_quantized[1][192][96]; // 18432 B  live[18,20]
    int8_t tensor_add_4_quantized[1][96][96]; // 9216 B  live[21,22]
    int8_t tensor_mul_3_quantized[1][96][96]; // 9216 B  live[23,24]
    int8_t tensor_add_6_quantized[1][96][96]; // 9216 B  live[25,26]
    float tensor_sub[1][64][96]; // 24576 B  live[27,28]
    float tensor_flip_1[1][128][96]; // 49152 B  live[29,30]
    int8_t tensor_split_with_sizes_1_split_0_quantized[1][64][96]; // 6144 B  live[31,32]
    int8_t tensor_conv1d_11_quantized[1][192][96]; // 18432 B  live[33,34]
    int8_t tensor_conv1d_12_quantized[1][192][96]; // 18432 B  live[35,37]
    float tensor_add_7[1][96][96]; // 36864 B  live[38,44]
    int8_t tensor_conv1d_15_quantized[1][192][96]; // 18432 B  live[45,46]
    int8_t tensor_conv1d_16_quantized[1][192][96]; // 18432 B  live[47,49]
    int8_t tensor_add_11_quantized[1][96][96]; // 9216 B  live[50,51]
    int8_t tensor_mul_7_quantized[1][96][96]; // 9216 B  live[52,53]
    int8_t tensor_add_13_quantized[1][96][96]; // 9216 B  live[54,55]
    float tensor_sub_1[1][64][96]; // 24576 B  live[56,57]
    float tensor_flip_2[1][128][96]; // 49152 B  live[58,59]
    int8_t tensor_split_with_sizes_2_split_0_quantized[1][64][96]; // 6144 B  live[60,61]
    int8_t tensor_conv1d_21_quantized[1][192][96]; // 18432 B  live[62,63]
    int8_t tensor_conv1d_22_quantized[1][192][96]; // 18432 B  live[64,66]
    float tensor_add_14[1][96][96]; // 36864 B  live[67,73]
    int8_t tensor_conv1d_25_quantized[1][192][96]; // 18432 B  live[74,75]
    int8_t tensor_conv1d_26_quantized[1][192][96]; // 18432 B  live[76,78]
    int8_t tensor_add_18_quantized[1][96][96]; // 9216 B  live[79,80]
    int8_t tensor_mul_11_quantized[1][96][96]; // 9216 B  live[81,82]
    int8_t tensor_add_20_quantized[1][96][96]; // 9216 B  live[83,84]
    float tensor_sub_2[1][64][96]; // 24576 B  live[85,86]
    float tensor_flip_3[1][128][96]; // 49152 B  live[87,88]
    int8_t tensor_split_with_sizes_3_split_0_quantized[1][64][96]; // 6144 B  live[89,90]
    int8_t tensor_conv1d_31_quantized[1][192][96]; // 18432 B  live[91,92]
    int8_t tensor_conv1d_32_quantized[1][192][96]; // 18432 B  live[93,95]
    float tensor_add_21[1][96][96]; // 36864 B  live[96,102]
    int8_t tensor_conv1d_35_quantized[1][192][96]; // 18432 B  live[103,104]
    int8_t tensor_conv1d_36_quantized[1][192][96]; // 18432 B  live[105,107]
    int8_t tensor_add_25_quantized[1][96][96]; // 9216 B  live[108,109]
    int8_t tensor_mul_15_quantized[1][96][96]; // 9216 B  live[110,111]
    int8_t tensor_add_27_quantized[1][96][96]; // 9216 B  live[112,113]
    float tensor_sub_3[1][64][96]; // 24576 B  live[114,115]
    int8_t tensor_cat_3_quantized[1][128][96]; // 12288 B  live[116,117]
    int8_t tensor_conv1d_41_quantized[1][192][99]; // 19008 B  live[118,119]
    int8_t tensor_slice_57__s8[1][96][192]; // 18432 B  live[120,121]
    int8_t tensor_leaky_relu_2_quantized[1][96][192]; // 18432 B  live[122,123]
    float tensor_add_28[1][96][192]; // 73728 B  live[124,127]
    int8_t tensor_leaky_relu_6_quantized[1][96][192]; // 18432 B  live[128,129]
    int8_t tensor_leaky_relu_7_quantized[1][96][192]; // 18432 B  live[130,131]
    int8_t tensor_permute_1__s8[1][48][195][2]; // 18720 B  live[132,133]
    float tensor_slice_58[1][48][384]; // 73728 B  live[134,137]
    int8_t tensor_leaky_relu_11_quantized[1][48][384]; // 18432 B  live[138,139]
    float tensor_add_32[1][48][384]; // 73728 B  live[140,143]
    float tensor_conv1d_55[1][48][387]; // 74304 B  live[144,145]
    float tensor_slice_59[1][24][768]; // 73728 B  live[146,156]
    int8_t tensor_leaky_relu_18_quantized[1][24][768]; // 18432 B  live[157,160]
    int8_t tensor_conv1d_65_quantized[1][24][768]; // 18432 B  live[161,164]
    float tensor_add_42[1][24][768]; // 73728 B  live[165,172]
    float tensor_conv1d_74[1][24][771]; // 74016 B  live[173,174]
    float tensor_slice_60[1][12][1536]; // 73728 B  live[175,188]
    float tensor_conv1d_89[1][12][1536]; // 73728 B  live[189,192]
    float tensor_conv1d_90[1][12][1536]; // 73728 B  live[193,198]
    int8_t tensor_conv1d_91_quantized[1][12][1536]; // 18432 B  live[199,204]
    float tensor_conv1d_92[1][12][1536]; // 73728 B  live[205,210]
    float tensor_pad_4[1][12][1537]; // 73776 B  live[211,212]
    float tensor_view_4[4][18][1537]; // 442656 B  live[213,215]
    float tensor_exp[4][9][1537]; // 221328 B  live[216,222]
    float tensor_convolution[4][1][6160]; // 98560 B  live[223,225]
    float tensor_mul_19[4][1][6160]; // 98560 B  live[226,227]
    float tensor_convolution_2[1][4][24576]; // 393216 B  live[228,229]
};
extern union tensor_union_0 *tu0;

union tensor_union_1 {   // 442656 B, 35 tensors, PSRAM (acc=78)
    float tensor_split_with_sizes_split_0[1][64][96]; // 24576 B  live[1,28]
    float tensor_split_with_sizes_1_split_0[1][64][96]; // 24576 B  live[30,57]
    float tensor_split_with_sizes_2_split_0[1][64][96]; // 24576 B  live[59,86]
    float tensor_split_with_sizes_3_split_0[1][64][96]; // 24576 B  live[88,115]
    int8_t tensor_leaky_relu_quantized[1][192][96]; // 18432 B  live[117,118]
    int8_t tensor_permute__s8[1][96][99][2]; // 19008 B  live[119,120]
    float tensor_slice_57[1][96][192]; // 73728 B  live[121,124]
    int8_t tensor_leaky_relu_4_quantized[1][96][192]; // 18432 B  live[125,126]
    float tensor_add_29[1][96][192]; // 73728 B  live[127,130]
    int8_t tensor_conv1d_48_quantized[1][96][195]; // 18720 B  live[131,132]
    int8_t tensor_slice_58__s8[1][48][384]; // 18432 B  live[133,134]
    int8_t tensor_leaky_relu_9_quantized[1][48][384]; // 18432 B  live[135,136]
    float tensor_add_31[1][48][384]; // 73728 B  live[137,140]
    int8_t tensor_leaky_relu_13_quantized[1][48][384]; // 18432 B  live[141,142]
    float tensor_leaky_relu_14[1][48][384]; // 73728 B  live[143,144]
    float tensor_permute_2[1][24][387][2]; // 74304 B  live[145,146]
    int8_t tensor_leaky_relu_15_quantized[1][24][768]; // 18432 B  live[147,150]
    int8_t tensor_conv1d_57_quantized[1][24][768]; // 18432 B  live[151,154]
    float tensor_add_37[1][24][768]; // 73728 B  live[155,164]
    int8_t tensor_leaky_relu_31_quantized[1][24][768]; // 18432 B  live[165,168]
    int8_t tensor_conv1d_61_quantized[1][24][768]; // 18432 B  live[169,172]
    float tensor_permute_3[1][12][771][2]; // 74016 B  live[174,175]
    float tensor_leaky_relu_34[1][12][1536]; // 73728 B  live[176,179]
    float tensor_leaky_relu_35[1][12][1536]; // 73728 B  live[180,183]
    float tensor_conv1d_82[1][12][1536]; // 73728 B  live[184,188]
    int8_t tensor_conv1d_77_quantized[1][12][1536]; // 18432 B  live[190,194]
    float tensor_leaky_relu_43[1][12][1536]; // 73728 B  live[195,197]
    float tensor_add_53[1][12][1536]; // 73728 B  live[198,210]
    float tensor_conv1d_93[1][72][1537]; // 442656 B  live[212,213]
    float tensor_slice_61[4][9][1537]; // 221328 B  live[214,216]
    float tensor_sin[4][9][1537]; // 221328 B  live[217,218]
    float tensor_cos[4][9][1537]; // 221328 B  live[219,221]
    float tensor_mul_18[4][9][1537]; // 221328 B  live[222,224]
    float tensor_add_56[4][1][6160]; // 98560 B  live[225,226]
    float tensor_view_5[1][4][6144]; // 98304 B  live[227,228]
};
extern union tensor_union_1 *tu1;

union tensor_union_2 {   // 221328 B, 30 tensors, PSRAM (acc=61)
    float tensor_split_with_sizes_split_1[1][64][96]; // 24576 B  live[1,27]
    float tensor_cat[1][128][96]; // 49152 B  live[28,29]
    float tensor_split_with_sizes_1_split_1[1][64][96]; // 24576 B  live[30,56]
    float tensor_cat_1[1][128][96]; // 49152 B  live[57,58]
    float tensor_split_with_sizes_2_split_1[1][64][96]; // 24576 B  live[59,85]
    float tensor_cat_2[1][128][96]; // 49152 B  live[86,87]
    float tensor_split_with_sizes_3_split_1[1][64][96]; // 24576 B  live[88,114]
    float tensor_cat_3[1][128][96]; // 49152 B  live[115,116]
    int8_t tensor_leaky_relu_1_quantized[1][96][192]; // 18432 B  live[121,122]
    int8_t tensor_conv1d_43_quantized[1][96][192]; // 18432 B  live[123,124]
    int8_t tensor_conv1d_45_quantized[1][96][192]; // 18432 B  live[126,127]
    int8_t tensor_conv1d_47_quantized[1][96][192]; // 18432 B  live[129,130]
    int8_t tensor_leaky_relu_8_quantized[1][48][384]; // 18432 B  live[134,135]
    int8_t tensor_conv1d_50_quantized[1][48][384]; // 18432 B  live[136,137]
    int8_t tensor_conv1d_52_quantized[1][48][384]; // 18432 B  live[139,140]
    int8_t tensor_conv1d_54_quantized[1][48][384]; // 18432 B  live[142,143]
    int8_t tensor_leaky_relu_16_quantized[1][24][768]; // 18432 B  live[148,151]
    int8_t tensor_conv1d_63_quantized[1][24][768]; // 18432 B  live[152,155]
    float tensor_add_41[1][24][768]; // 73728 B  live[156,165]
    int8_t tensor_leaky_relu_20_quantized[1][24][768]; // 18432 B  live[166,169]
    int8_t tensor_conv1d_67_quantized[1][24][768]; // 18432 B  live[170,172]
    float tensor_conv1d_75[1][12][1536]; // 73728 B  live[177,180]
    float tensor_leaky_relu_41[1][12][1536]; // 73728 B  live[181,184]
    float tensor_conv1d_88[1][12][1536]; // 73728 B  live[185,186]
    float tensor_add_45[1][12][1536]; // 73728 B  live[187,200]
    float tensor_add_49[1][12][1536]; // 73728 B  live[201,210]
    float tensor_slice_62[4][9][1537]; // 221328 B  live[215,217]
    float tensor_mul_16[4][9][1537]; // 221328 B  live[218,220]
    float tensor_mul_17[4][9][1537]; // 221328 B  live[221,223]
    float tensor_convolution_1[4][1][6160]; // 98560 B  live[224,225]
};
extern union tensor_union_2 *tu2;

union tensor_union_3 {   // 221328 B, 43 tensors, PSRAM (acc=94)
    int8_t tensor_conv1d_quantized[1][96][96]; // 9216 B  live[3,9]
    int8_t tensor_conv1d_3_quantized[1][192][96]; // 18432 B  live[10,11]
    int8_t tensor_conv1d_4_quantized[1][192][96]; // 18432 B  live[12,14]
    float tensor_add_2[1][96][96]; // 36864 B  live[15,21]
    int8_t tensor_conv1d_7_quantized[1][192][96]; // 18432 B  live[22,23]
    int8_t tensor_conv1d_8_quantized[1][96][96]; // 9216 B  live[24,25]
    int8_t tensor_conv1d_9_quantized[1][64][96]; // 6144 B  live[26,27]
    int8_t tensor_conv1d_10_quantized[1][96][96]; // 9216 B  live[32,38]
    int8_t tensor_conv1d_13_quantized[1][192][96]; // 18432 B  live[39,40]
    int8_t tensor_conv1d_14_quantized[1][192][96]; // 18432 B  live[41,43]
    float tensor_add_9[1][96][96]; // 36864 B  live[44,50]
    int8_t tensor_conv1d_17_quantized[1][192][96]; // 18432 B  live[51,52]
    int8_t tensor_conv1d_18_quantized[1][96][96]; // 9216 B  live[53,54]
    int8_t tensor_conv1d_19_quantized[1][64][96]; // 6144 B  live[55,56]
    int8_t tensor_conv1d_20_quantized[1][96][96]; // 9216 B  live[61,67]
    int8_t tensor_conv1d_23_quantized[1][192][96]; // 18432 B  live[68,69]
    int8_t tensor_conv1d_24_quantized[1][192][96]; // 18432 B  live[70,72]
    float tensor_add_16[1][96][96]; // 36864 B  live[73,79]
    int8_t tensor_conv1d_27_quantized[1][192][96]; // 18432 B  live[80,81]
    int8_t tensor_conv1d_28_quantized[1][96][96]; // 9216 B  live[82,83]
    int8_t tensor_conv1d_29_quantized[1][64][96]; // 6144 B  live[84,85]
    int8_t tensor_conv1d_30_quantized[1][96][96]; // 9216 B  live[90,96]
    int8_t tensor_conv1d_33_quantized[1][192][96]; // 18432 B  live[97,98]
    int8_t tensor_conv1d_34_quantized[1][192][96]; // 18432 B  live[99,101]
    float tensor_add_23[1][96][96]; // 36864 B  live[102,108]
    int8_t tensor_conv1d_37_quantized[1][192][96]; // 18432 B  live[109,110]
    int8_t tensor_conv1d_38_quantized[1][96][96]; // 9216 B  live[111,112]
    int8_t tensor_conv1d_39_quantized[1][64][96]; // 6144 B  live[113,114]
    int8_t tensor_leaky_relu_3_quantized[1][96][192]; // 18432 B  live[124,125]
    int8_t tensor_leaky_relu_5_quantized[1][96][192]; // 18432 B  live[127,128]
    int8_t tensor_leaky_relu_10_quantized[1][48][384]; // 18432 B  live[137,138]
    int8_t tensor_leaky_relu_12_quantized[1][48][384]; // 18432 B  live[140,141]
    int8_t tensor_leaky_relu_22_quantized[1][24][768]; // 18432 B  live[149,152]
    int8_t tensor_conv1d_69_quantized[1][24][768]; // 18432 B  live[153,156]
    int8_t tensor_leaky_relu_24_quantized[1][24][768]; // 18432 B  live[158,161]
    int8_t tensor_conv1d_71_quantized[1][24][768]; // 18432 B  live[162,165]
    int8_t tensor_leaky_relu_26_quantized[1][24][768]; // 18432 B  live[167,170]
    int8_t tensor_conv1d_73_quantized[1][24][768]; // 18432 B  live[171,172]
    float tensor_conv1d_81[1][12][1536]; // 73728 B  live[178,181]
    float tensor_leaky_relu_47[1][12][1536]; // 73728 B  live[182,185]
    float tensor_add_52[1][12][1536]; // 73728 B  live[186,198]
    float tensor_add_46[1][12][1536]; // 73728 B  live[200,210]
    float tensor_sin_1[4][9][1537]; // 221328 B  live[220,222]
};
extern union tensor_union_3 *tu3;

union tensor_union_4 {   // 73728 B, 33 tensors, SRAM (acc=66)
    int8_t tensor_mul_quantized[1][96][96]; // 9216 B  live[5,6]
    int8_t tensor_slice_3__s8[1][96][96]; // 9216 B  live[7,9]
    int8_t tensor_mul_1_quantized[1][96][96]; // 9216 B  live[11,12]
    int8_t tensor_slice_7__s8[1][96][96]; // 9216 B  live[13,15]
    int8_t tensor_mul_2_quantized[1][96][96]; // 9216 B  live[17,18]
    int8_t tensor_slice_11__s8[1][96][96]; // 9216 B  live[19,21]
    int8_t tensor_mul_4_quantized[1][96][96]; // 9216 B  live[34,35]
    int8_t tensor_slice_17__s8[1][96][96]; // 9216 B  live[36,38]
    int8_t tensor_mul_5_quantized[1][96][96]; // 9216 B  live[40,41]
    int8_t tensor_slice_21__s8[1][96][96]; // 9216 B  live[42,44]
    int8_t tensor_mul_6_quantized[1][96][96]; // 9216 B  live[46,47]
    int8_t tensor_slice_25__s8[1][96][96]; // 9216 B  live[48,50]
    int8_t tensor_mul_8_quantized[1][96][96]; // 9216 B  live[63,64]
    int8_t tensor_slice_31__s8[1][96][96]; // 9216 B  live[65,67]
    int8_t tensor_mul_9_quantized[1][96][96]; // 9216 B  live[69,70]
    int8_t tensor_slice_35__s8[1][96][96]; // 9216 B  live[71,73]
    int8_t tensor_mul_10_quantized[1][96][96]; // 9216 B  live[75,76]
    int8_t tensor_slice_39__s8[1][96][96]; // 9216 B  live[77,79]
    int8_t tensor_mul_12_quantized[1][96][96]; // 9216 B  live[92,93]
    int8_t tensor_slice_45__s8[1][96][96]; // 9216 B  live[94,96]
    int8_t tensor_mul_13_quantized[1][96][96]; // 9216 B  live[98,99]
    int8_t tensor_slice_49__s8[1][96][96]; // 9216 B  live[100,102]
    int8_t tensor_mul_14_quantized[1][96][96]; // 9216 B  live[104,105]
    int8_t tensor_slice_53__s8[1][96][96]; // 9216 B  live[106,108]
    int8_t tensor_leaky_relu_28_quantized[1][24][768]; // 18432 B  live[150,153]
    float tensor_add_34[1][24][768]; // 73728 B  live[154,163]
    float tensor_add_38[1][24][768]; // 73728 B  live[164,172]
    float tensor_conv1d_87[1][12][1536]; // 73728 B  live[179,182]
    float tensor_conv1d_76[1][12][1536]; // 73728 B  live[183,187]
    float tensor_add_48[1][12][1536]; // 73728 B  live[188,201]
    int8_t tensor_conv1d_79_quantized[1][12][1536]; // 18432 B  live[202,206]
    float tensor_leaky_relu_45[1][12][1536]; // 73728 B  live[207,209]
    float tensor_leaky_relu_52[1][12][1536]; // 73728 B  live[210,211]
};
extern union tensor_union_4 *tu4;

union tensor_union_5 {   // 73728 B, 14 tensors, PSRAM (acc=28)
    int8_t tensor_slice_4__s8[1][96][96]; // 9216 B  live[8,25]
    int8_t tensor_slice_18__s8[1][96][96]; // 9216 B  live[37,54]
    int8_t tensor_slice_32__s8[1][96][96]; // 9216 B  live[66,83]
    int8_t tensor_slice_46__s8[1][96][96]; // 9216 B  live[95,112]
    int8_t tensor_leaky_relu_17_quantized[1][24][768]; // 18432 B  live[154,157]
    int8_t tensor_leaky_relu_30_quantized[1][24][768]; // 18432 B  live[159,162]
    float tensor_add_35[1][24][768]; // 73728 B  live[163,172]
    float tensor_leaky_relu_48[1][12][1536]; // 73728 B  live[186,189]
    int8_t tensor_conv1d_83_quantized[1][12][1536]; // 18432 B  live[191,195]
    float tensor_conv1d_78[1][12][1536]; // 73728 B  live[196,200]
    int8_t tensor_leaky_relu_44_quantized[1][12][1536]; // 18432 B  live[201,203]
    float tensor_leaky_relu_51[1][12][1536]; // 73728 B  live[204,205]
    float tensor_leaky_relu_39[1][12][1536]; // 73728 B  live[206,208]
    float tensor_conv1d_86[1][12][1536]; // 73728 B  live[209,210]
};
extern union tensor_union_5 *tu5;

union tensor_union_6 {   // 73728 B, 19 tensors, PSRAM (acc=38)
    int8_t tensor_add_quantized[1][96][96]; // 9216 B  live[9,10]
    int8_t tensor_slice_8__s8[1][96][96]; // 9216 B  live[14,25]
    int8_t tensor_add_7_quantized[1][96][96]; // 9216 B  live[38,39]
    int8_t tensor_slice_22__s8[1][96][96]; // 9216 B  live[43,54]
    int8_t tensor_add_14_quantized[1][96][96]; // 9216 B  live[67,68]
    int8_t tensor_slice_36__s8[1][96][96]; // 9216 B  live[72,83]
    int8_t tensor_add_21_quantized[1][96][96]; // 9216 B  live[96,97]
    int8_t tensor_slice_50__s8[1][96][96]; // 9216 B  live[101,112]
    int8_t tensor_leaky_relu_23_quantized[1][24][768]; // 18432 B  live[155,158]
    int8_t tensor_conv1d_59_quantized[1][24][768]; // 18432 B  live[160,163]
    int8_t tensor_leaky_relu_25_quantized[1][24][768]; // 18432 B  live[164,167]
    int8_t tensor_leaky_relu_32_quantized[1][24][768]; // 18432 B  live[168,171]
    float tensor_leaky_relu_33[1][24][768]; // 73728 B  live[172,173]
    int8_t tensor_leaky_relu_36_quantized[1][12][1536]; // 18432 B  live[187,190]
    float tensor_leaky_relu_49[1][12][1536]; // 73728 B  live[192,193]
    float tensor_leaky_relu_37[1][12][1536]; // 73728 B  live[194,196]
    float tensor_conv1d_84[1][12][1536]; // 73728 B  live[197,201]
    int8_t tensor_conv1d_85_quantized[1][12][1536]; // 18432 B  live[203,207]
    float tensor_conv1d_80[1][12][1536]; // 73728 B  live[208,210]
};
extern union tensor_union_6 *tu6;

union tensor_union_7 {   // 18432 B, 13 tensors, SRAM (acc=26)
    int8_t tensor_add_2_quantized[1][96][96]; // 9216 B  live[15,16]
    int8_t tensor_slice_12__s8[1][96][96]; // 9216 B  live[20,25]
    int8_t tensor_add_9_quantized[1][96][96]; // 9216 B  live[44,45]
    int8_t tensor_slice_26__s8[1][96][96]; // 9216 B  live[49,54]
    int8_t tensor_add_16_quantized[1][96][96]; // 9216 B  live[73,74]
    int8_t tensor_slice_40__s8[1][96][96]; // 9216 B  live[78,83]
    int8_t tensor_add_23_quantized[1][96][96]; // 9216 B  live[102,103]
    int8_t tensor_slice_54__s8[1][96][96]; // 9216 B  live[107,112]
    int8_t tensor_leaky_relu_29_quantized[1][24][768]; // 18432 B  live[156,159]
    int8_t tensor_leaky_relu_19_quantized[1][24][768]; // 18432 B  live[163,166]
    int8_t tensor_leaky_relu_42_quantized[1][12][1536]; // 18432 B  live[188,191]
    int8_t tensor_leaky_relu_50_quantized[1][12][1536]; // 18432 B  live[198,199]
    int8_t tensor_leaky_relu_38_quantized[1][12][1536]; // 18432 B  live[200,202]
};
extern union tensor_union_7 *tu7;

// persistent / standalone buffers (live: produced or graph I/O)
extern float (*tensor_z_p_p)[128][96]; // 49152 B PSRAM
extern float (*tensor_audio_p)[1][24576]; // 98304 B PSRAM
#define tensor_z_p (*tensor_z_p_p)
#define tensor_audio (*tensor_audio_p)

// -------------------------------------------------------------
// dead: produced and consumed by nothing (inert)
// kept commented for auditability; not referenced by run_model. Safe to delete.
// -------------------------------------------------------------
// static float tensor_conv1d[1][96][96];
// static float tensor_conv1d_1[1][192][96];
// static float tensor_slice_1[1][96][96];
// static float tensor_slice_2[1][96][96];
// static float tensor_tanh[1][96][96];
// static float tensor_sigmoid[1][96][96];
// static float tensor_mul[1][96][96];
// static float tensor_slice_3[1][96][96];
// static float tensor_slice_4[1][96][96];
// static float tensor_add_1[1][96][96];
// static float tensor_conv1d_3[1][192][96];
// static float tensor_slice_5[1][96][96];
// static float tensor_slice_6[1][96][96];
// static float tensor_tanh_1[1][96][96];
// static float tensor_sigmoid_1[1][96][96];
// static float tensor_mul_1[1][96][96];
// static float tensor_slice_7[1][96][96];
// static float tensor_slice_8[1][96][96];
// static float tensor_add_3[1][96][96];
// static float tensor_conv1d_5[1][192][96];
// static float tensor_slice_9[1][96][96];
// static float tensor_slice_10[1][96][96];
// static float tensor_tanh_2[1][96][96];
// static float tensor_sigmoid_2[1][96][96];
// static float tensor_mul_2[1][96][96];
// static float tensor_slice_11[1][96][96];
// static float tensor_slice_12[1][96][96];
// static float tensor_add_4[1][96][96];
// static float tensor_add_5[1][96][96];
// static float tensor_conv1d_7[1][192][96];
// static float tensor_slice_13[1][96][96];
// static float tensor_slice_14[1][96][96];
// static float tensor_tanh_3[1][96][96];
// static float tensor_sigmoid_3[1][96][96];
// static float tensor_mul_3[1][96][96];
// static float tensor_conv1d_8[1][96][96];
// static float tensor_add_6[1][96][96];
// static float tensor_conv1d_9[1][64][96];
// static float tensor_conv1d_10[1][96][96];
// static float tensor_conv1d_11[1][192][96];
// static float tensor_slice_15[1][96][96];
// static float tensor_slice_16[1][96][96];
// static float tensor_tanh_4[1][96][96];
// static float tensor_sigmoid_4[1][96][96];
// static float tensor_mul_4[1][96][96];
// static float tensor_slice_17[1][96][96];
// static float tensor_slice_18[1][96][96];
// static float tensor_add_8[1][96][96];
// static float tensor_conv1d_13[1][192][96];
// static float tensor_slice_19[1][96][96];
// static float tensor_slice_20[1][96][96];
// static float tensor_tanh_5[1][96][96];
// static float tensor_sigmoid_5[1][96][96];
// static float tensor_mul_5[1][96][96];
// static float tensor_slice_21[1][96][96];
// static float tensor_slice_22[1][96][96];
// static float tensor_add_10[1][96][96];
// static float tensor_conv1d_15[1][192][96];
// static float tensor_slice_23[1][96][96];
// static float tensor_slice_24[1][96][96];
// static float tensor_tanh_6[1][96][96];
// static float tensor_sigmoid_6[1][96][96];
// static float tensor_mul_6[1][96][96];
// static float tensor_slice_25[1][96][96];
// static float tensor_slice_26[1][96][96];
// static float tensor_add_11[1][96][96];
// static float tensor_add_12[1][96][96];
// static float tensor_conv1d_17[1][192][96];
// static float tensor_slice_27[1][96][96];
// static float tensor_slice_28[1][96][96];
// static float tensor_tanh_7[1][96][96];
// static float tensor_sigmoid_7[1][96][96];
// static float tensor_mul_7[1][96][96];
// static float tensor_conv1d_18[1][96][96];
// static float tensor_add_13[1][96][96];
// static float tensor_conv1d_19[1][64][96];
// static float tensor_conv1d_20[1][96][96];
// static float tensor_conv1d_21[1][192][96];
// static float tensor_slice_29[1][96][96];
// static float tensor_slice_30[1][96][96];
// static float tensor_tanh_8[1][96][96];
// static float tensor_sigmoid_8[1][96][96];
// static float tensor_mul_8[1][96][96];
// static float tensor_slice_31[1][96][96];
// static float tensor_slice_32[1][96][96];
// static float tensor_add_15[1][96][96];
// static float tensor_conv1d_23[1][192][96];
// static float tensor_slice_33[1][96][96];
// static float tensor_slice_34[1][96][96];
// static float tensor_tanh_9[1][96][96];
// static float tensor_sigmoid_9[1][96][96];
// static float tensor_mul_9[1][96][96];
// static float tensor_slice_35[1][96][96];
// static float tensor_slice_36[1][96][96];
// static float tensor_add_17[1][96][96];
// static float tensor_conv1d_25[1][192][96];
// static float tensor_slice_37[1][96][96];
// static float tensor_slice_38[1][96][96];
// static float tensor_tanh_10[1][96][96];
// static float tensor_sigmoid_10[1][96][96];
// static float tensor_mul_10[1][96][96];
// static float tensor_slice_39[1][96][96];
// static float tensor_slice_40[1][96][96];
// static float tensor_add_18[1][96][96];
// static float tensor_add_19[1][96][96];
// static float tensor_conv1d_27[1][192][96];
// static float tensor_slice_41[1][96][96];
// static float tensor_slice_42[1][96][96];
// static float tensor_tanh_11[1][96][96];
// static float tensor_sigmoid_11[1][96][96];
// static float tensor_mul_11[1][96][96];
// static float tensor_conv1d_28[1][96][96];
// static float tensor_add_20[1][96][96];
// static float tensor_conv1d_29[1][64][96];
// static float tensor_conv1d_30[1][96][96];
// static float tensor_conv1d_31[1][192][96];
// static float tensor_slice_43[1][96][96];
// static float tensor_slice_44[1][96][96];
// static float tensor_tanh_12[1][96][96];
// static float tensor_sigmoid_12[1][96][96];
// static float tensor_mul_12[1][96][96];
// static float tensor_slice_45[1][96][96];
// static float tensor_slice_46[1][96][96];
// static float tensor_add_22[1][96][96];
// static float tensor_conv1d_33[1][192][96];
// static float tensor_slice_47[1][96][96];
// static float tensor_slice_48[1][96][96];
// static float tensor_tanh_13[1][96][96];
// static float tensor_sigmoid_13[1][96][96];
// static float tensor_mul_13[1][96][96];
// static float tensor_slice_49[1][96][96];
// static float tensor_slice_50[1][96][96];
// static float tensor_add_24[1][96][96];
// static float tensor_conv1d_35[1][192][96];
// static float tensor_slice_51[1][96][96];
// static float tensor_slice_52[1][96][96];
// static float tensor_tanh_14[1][96][96];
// static float tensor_sigmoid_14[1][96][96];
// static float tensor_mul_14[1][96][96];
// static float tensor_slice_53[1][96][96];
// static float tensor_slice_54[1][96][96];
// static float tensor_add_25[1][96][96];
// static float tensor_add_26[1][96][96];
// static float tensor_conv1d_37[1][192][96];
// static float tensor_slice_55[1][96][96];
// static float tensor_slice_56[1][96][96];
// static float tensor_tanh_15[1][96][96];
// static float tensor_sigmoid_15[1][96][96];
// static float tensor_mul_15[1][96][96];
// static float tensor_conv1d_38[1][96][96];
// static float tensor_add_27[1][96][96];
// static float tensor_conv1d_39[1][64][96];
// static int8_t tensor_conv1d_40_quantized[1][192][96];
// static float tensor_conv1d_40[1][192][96];
// static float tensor_leaky_relu[1][192][96];
// static float tensor_view[1][96][2][99];
// static float tensor__unsafe_view[1][96][198];
// static float tensor_leaky_relu_1[1][96][192];
// static int8_t tensor_conv1d_42_quantized[1][96][192];
// static float tensor_conv1d_42[1][96][192];
// static float tensor_leaky_relu_2[1][96][192];
// static float tensor_conv1d_43[1][96][192];
// static float tensor_leaky_relu_3[1][96][192];
// static int8_t tensor_conv1d_44_quantized[1][96][192];
// static float tensor_conv1d_44[1][96][192];
// static float tensor_leaky_relu_4[1][96][192];
// static float tensor_conv1d_45[1][96][192];
// static float tensor_leaky_relu_5[1][96][192];
// static int8_t tensor_conv1d_46_quantized[1][96][192];
// static float tensor_conv1d_46[1][96][192];
// static float tensor_leaky_relu_6[1][96][192];
// static float tensor_conv1d_47[1][96][192];
// static float tensor_add_30[1][96][192];
// static float tensor_div[1][96][192];
// static float tensor_leaky_relu_7[1][96][192];
// static float tensor_view_1[1][48][2][195];
// static float tensor__unsafe_view_1[1][48][390];
// static float tensor_leaky_relu_8[1][48][384];
// static int8_t tensor_conv1d_49_quantized[1][48][384];
// static float tensor_conv1d_49[1][48][384];
// static float tensor_leaky_relu_9[1][48][384];
// static float tensor_conv1d_50[1][48][384];
// static float tensor_leaky_relu_10[1][48][384];
// static int8_t tensor_conv1d_51_quantized[1][48][384];
// static float tensor_conv1d_51[1][48][384];
// static float tensor_leaky_relu_11[1][48][384];
// static float tensor_conv1d_52[1][48][384];
// static float tensor_leaky_relu_12[1][48][384];
// static int8_t tensor_conv1d_53_quantized[1][48][384];
// static float tensor_conv1d_53[1][48][384];
// static float tensor_leaky_relu_13[1][48][384];
// static float tensor_conv1d_54[1][48][384];
// static float tensor_add_33[1][48][384];
// static float tensor_div_1[1][48][384];
// static float tensor_view_2[1][24][2][387];
// static float tensor__unsafe_view_2[1][24][774];
// static float tensor_leaky_relu_15[1][24][768];
// static int8_t tensor_conv1d_56_quantized[1][24][768];
// static int8_t tensor_conv1d_62_quantized[1][24][768];
// static int8_t tensor_conv1d_68_quantized[1][24][768];
// static float tensor_conv1d_56[1][24][768];
// static float tensor_conv1d_62[1][24][768];
// static float tensor_conv1d_68[1][24][768];
// static float tensor_leaky_relu_16[1][24][768];
// static float tensor_leaky_relu_22[1][24][768];
// static float tensor_leaky_relu_28[1][24][768];
// static float tensor_conv1d_57[1][24][768];
// static float tensor_conv1d_63[1][24][768];
// static float tensor_conv1d_69[1][24][768];
// static float tensor_leaky_relu_17[1][24][768];
// static float tensor_leaky_relu_23[1][24][768];
// static float tensor_leaky_relu_29[1][24][768];
// static int8_t tensor_conv1d_58_quantized[1][24][768];
// static int8_t tensor_conv1d_64_quantized[1][24][768];
// static int8_t tensor_conv1d_70_quantized[1][24][768];
// static float tensor_conv1d_58[1][24][768];
// static float tensor_conv1d_64[1][24][768];
// static float tensor_conv1d_70[1][24][768];
// static float tensor_leaky_relu_18[1][24][768];
// static float tensor_leaky_relu_24[1][24][768];
// static float tensor_leaky_relu_30[1][24][768];
// static float tensor_conv1d_59[1][24][768];
// static float tensor_conv1d_65[1][24][768];
// static float tensor_conv1d_71[1][24][768];
// static float tensor_leaky_relu_19[1][24][768];
// static float tensor_leaky_relu_25[1][24][768];
// static float tensor_leaky_relu_31[1][24][768];
// static int8_t tensor_conv1d_60_quantized[1][24][768];
// static int8_t tensor_conv1d_66_quantized[1][24][768];
// static int8_t tensor_conv1d_72_quantized[1][24][768];
// static float tensor_conv1d_60[1][24][768];
// static float tensor_conv1d_66[1][24][768];
// static float tensor_conv1d_72[1][24][768];
// static float tensor_leaky_relu_20[1][24][768];
// static float tensor_leaky_relu_26[1][24][768];
// static float tensor_leaky_relu_32[1][24][768];
// static float tensor_conv1d_61[1][24][768];
// static float tensor_conv1d_67[1][24][768];
// static float tensor_conv1d_73[1][24][768];
// static float tensor_add_36[1][24][768];
// static float tensor_add_39[1][24][768];
// static float tensor_add_43[1][24][768];
// static float tensor_add_40[1][24][768];
// static float tensor_add_44[1][24][768];
// static float tensor_div_2[1][24][768];
// static float tensor_view_3[1][12][2][771];
// static float tensor__unsafe_view_3[1][12][1542];
// static float tensor_leaky_relu_36[1][12][1536];
// static float tensor_leaky_relu_42[1][12][1536];
// static float tensor_conv1d_77[1][12][1536];
// static float tensor_conv1d_83[1][12][1536];
// static float tensor_leaky_relu_50[1][12][1536];
// static float tensor_leaky_relu_38[1][12][1536];
// static float tensor_leaky_relu_44[1][12][1536];
// static float tensor_conv1d_91[1][12][1536];
// static float tensor_conv1d_79[1][12][1536];
// static float tensor_conv1d_85[1][12][1536];
// static float tensor_add_54[1][12][1536];
// static float tensor_add_47[1][12][1536];
// static float tensor_add_50[1][12][1536];
// static float tensor_add_51[1][12][1536];
// static float tensor_add_55[1][12][1536];
// static float tensor_div_3[1][12][1536];
// static float tensor_slice_63[4][1][6144];

// access macros -> tuN->member (real typed arrays)
#define tensor_flip (tu0->tensor_flip)
#define tensor_split_with_sizes_split_0_quantized (tu0->tensor_split_with_sizes_split_0_quantized)
#define tensor_conv1d_1_quantized (tu0->tensor_conv1d_1_quantized)
#define tensor_conv1d_2_quantized (tu0->tensor_conv1d_2_quantized)
#define tensor_add (tu0->tensor_add)
#define tensor_conv1d_5_quantized (tu0->tensor_conv1d_5_quantized)
#define tensor_conv1d_6_quantized (tu0->tensor_conv1d_6_quantized)
#define tensor_add_4_quantized (tu0->tensor_add_4_quantized)
#define tensor_mul_3_quantized (tu0->tensor_mul_3_quantized)
#define tensor_add_6_quantized (tu0->tensor_add_6_quantized)
#define tensor_sub (tu0->tensor_sub)
#define tensor_flip_1 (tu0->tensor_flip_1)
#define tensor_split_with_sizes_1_split_0_quantized (tu0->tensor_split_with_sizes_1_split_0_quantized)
#define tensor_conv1d_11_quantized (tu0->tensor_conv1d_11_quantized)
#define tensor_conv1d_12_quantized (tu0->tensor_conv1d_12_quantized)
#define tensor_add_7 (tu0->tensor_add_7)
#define tensor_conv1d_15_quantized (tu0->tensor_conv1d_15_quantized)
#define tensor_conv1d_16_quantized (tu0->tensor_conv1d_16_quantized)
#define tensor_add_11_quantized (tu0->tensor_add_11_quantized)
#define tensor_mul_7_quantized (tu0->tensor_mul_7_quantized)
#define tensor_add_13_quantized (tu0->tensor_add_13_quantized)
#define tensor_sub_1 (tu0->tensor_sub_1)
#define tensor_flip_2 (tu0->tensor_flip_2)
#define tensor_split_with_sizes_2_split_0_quantized (tu0->tensor_split_with_sizes_2_split_0_quantized)
#define tensor_conv1d_21_quantized (tu0->tensor_conv1d_21_quantized)
#define tensor_conv1d_22_quantized (tu0->tensor_conv1d_22_quantized)
#define tensor_add_14 (tu0->tensor_add_14)
#define tensor_conv1d_25_quantized (tu0->tensor_conv1d_25_quantized)
#define tensor_conv1d_26_quantized (tu0->tensor_conv1d_26_quantized)
#define tensor_add_18_quantized (tu0->tensor_add_18_quantized)
#define tensor_mul_11_quantized (tu0->tensor_mul_11_quantized)
#define tensor_add_20_quantized (tu0->tensor_add_20_quantized)
#define tensor_sub_2 (tu0->tensor_sub_2)
#define tensor_flip_3 (tu0->tensor_flip_3)
#define tensor_split_with_sizes_3_split_0_quantized (tu0->tensor_split_with_sizes_3_split_0_quantized)
#define tensor_conv1d_31_quantized (tu0->tensor_conv1d_31_quantized)
#define tensor_conv1d_32_quantized (tu0->tensor_conv1d_32_quantized)
#define tensor_add_21 (tu0->tensor_add_21)
#define tensor_conv1d_35_quantized (tu0->tensor_conv1d_35_quantized)
#define tensor_conv1d_36_quantized (tu0->tensor_conv1d_36_quantized)
#define tensor_add_25_quantized (tu0->tensor_add_25_quantized)
#define tensor_mul_15_quantized (tu0->tensor_mul_15_quantized)
#define tensor_add_27_quantized (tu0->tensor_add_27_quantized)
#define tensor_sub_3 (tu0->tensor_sub_3)
#define tensor_cat_3_quantized (tu0->tensor_cat_3_quantized)
#define tensor_conv1d_41_quantized (tu0->tensor_conv1d_41_quantized)
#define tensor_slice_57__s8 (tu0->tensor_slice_57__s8)
#define tensor_leaky_relu_2_quantized (tu0->tensor_leaky_relu_2_quantized)
#define tensor_add_28 (tu0->tensor_add_28)
#define tensor_leaky_relu_6_quantized (tu0->tensor_leaky_relu_6_quantized)
#define tensor_leaky_relu_7_quantized (tu0->tensor_leaky_relu_7_quantized)
#define tensor_permute_1__s8 (tu0->tensor_permute_1__s8)
#define tensor_slice_58 (tu0->tensor_slice_58)
#define tensor_leaky_relu_11_quantized (tu0->tensor_leaky_relu_11_quantized)
#define tensor_add_32 (tu0->tensor_add_32)
#define tensor_conv1d_55 (tu0->tensor_conv1d_55)
#define tensor_slice_59 (tu0->tensor_slice_59)
#define tensor_leaky_relu_18_quantized (tu0->tensor_leaky_relu_18_quantized)
#define tensor_conv1d_65_quantized (tu0->tensor_conv1d_65_quantized)
#define tensor_add_42 (tu0->tensor_add_42)
#define tensor_conv1d_74 (tu0->tensor_conv1d_74)
#define tensor_slice_60 (tu0->tensor_slice_60)
#define tensor_conv1d_89 (tu0->tensor_conv1d_89)
#define tensor_conv1d_90 (tu0->tensor_conv1d_90)
#define tensor_conv1d_91_quantized (tu0->tensor_conv1d_91_quantized)
#define tensor_conv1d_92 (tu0->tensor_conv1d_92)
#define tensor_pad_4 (tu0->tensor_pad_4)
#define tensor_view_4 (tu0->tensor_view_4)
#define tensor_exp (tu0->tensor_exp)
#define tensor_convolution (tu0->tensor_convolution)
#define tensor_mul_19 (tu0->tensor_mul_19)
#define tensor_convolution_2 (tu0->tensor_convolution_2)
#define tensor_split_with_sizes_split_0 (tu1->tensor_split_with_sizes_split_0)
#define tensor_split_with_sizes_1_split_0 (tu1->tensor_split_with_sizes_1_split_0)
#define tensor_split_with_sizes_2_split_0 (tu1->tensor_split_with_sizes_2_split_0)
#define tensor_split_with_sizes_3_split_0 (tu1->tensor_split_with_sizes_3_split_0)
#define tensor_leaky_relu_quantized (tu1->tensor_leaky_relu_quantized)
#define tensor_permute__s8 (tu1->tensor_permute__s8)
#define tensor_slice_57 (tu1->tensor_slice_57)
#define tensor_leaky_relu_4_quantized (tu1->tensor_leaky_relu_4_quantized)
#define tensor_add_29 (tu1->tensor_add_29)
#define tensor_conv1d_48_quantized (tu1->tensor_conv1d_48_quantized)
#define tensor_slice_58__s8 (tu1->tensor_slice_58__s8)
#define tensor_leaky_relu_9_quantized (tu1->tensor_leaky_relu_9_quantized)
#define tensor_add_31 (tu1->tensor_add_31)
#define tensor_leaky_relu_13_quantized (tu1->tensor_leaky_relu_13_quantized)
#define tensor_leaky_relu_14 (tu1->tensor_leaky_relu_14)
#define tensor_permute_2 (tu1->tensor_permute_2)
#define tensor_leaky_relu_15_quantized (tu1->tensor_leaky_relu_15_quantized)
#define tensor_conv1d_57_quantized (tu1->tensor_conv1d_57_quantized)
#define tensor_add_37 (tu1->tensor_add_37)
#define tensor_leaky_relu_31_quantized (tu1->tensor_leaky_relu_31_quantized)
#define tensor_conv1d_61_quantized (tu1->tensor_conv1d_61_quantized)
#define tensor_permute_3 (tu1->tensor_permute_3)
#define tensor_leaky_relu_34 (tu1->tensor_leaky_relu_34)
#define tensor_leaky_relu_35 (tu1->tensor_leaky_relu_35)
#define tensor_conv1d_82 (tu1->tensor_conv1d_82)
#define tensor_conv1d_77_quantized (tu1->tensor_conv1d_77_quantized)
#define tensor_leaky_relu_43 (tu1->tensor_leaky_relu_43)
#define tensor_add_53 (tu1->tensor_add_53)
#define tensor_conv1d_93 (tu1->tensor_conv1d_93)
#define tensor_slice_61 (tu1->tensor_slice_61)
#define tensor_sin (tu1->tensor_sin)
#define tensor_cos (tu1->tensor_cos)
#define tensor_mul_18 (tu1->tensor_mul_18)
#define tensor_add_56 (tu1->tensor_add_56)
#define tensor_view_5 (tu1->tensor_view_5)
#define tensor_split_with_sizes_split_1 (tu2->tensor_split_with_sizes_split_1)
#define tensor_cat (tu2->tensor_cat)
#define tensor_split_with_sizes_1_split_1 (tu2->tensor_split_with_sizes_1_split_1)
#define tensor_cat_1 (tu2->tensor_cat_1)
#define tensor_split_with_sizes_2_split_1 (tu2->tensor_split_with_sizes_2_split_1)
#define tensor_cat_2 (tu2->tensor_cat_2)
#define tensor_split_with_sizes_3_split_1 (tu2->tensor_split_with_sizes_3_split_1)
#define tensor_cat_3 (tu2->tensor_cat_3)
#define tensor_leaky_relu_1_quantized (tu2->tensor_leaky_relu_1_quantized)
#define tensor_conv1d_43_quantized (tu2->tensor_conv1d_43_quantized)
#define tensor_conv1d_45_quantized (tu2->tensor_conv1d_45_quantized)
#define tensor_conv1d_47_quantized (tu2->tensor_conv1d_47_quantized)
#define tensor_leaky_relu_8_quantized (tu2->tensor_leaky_relu_8_quantized)
#define tensor_conv1d_50_quantized (tu2->tensor_conv1d_50_quantized)
#define tensor_conv1d_52_quantized (tu2->tensor_conv1d_52_quantized)
#define tensor_conv1d_54_quantized (tu2->tensor_conv1d_54_quantized)
#define tensor_leaky_relu_16_quantized (tu2->tensor_leaky_relu_16_quantized)
#define tensor_conv1d_63_quantized (tu2->tensor_conv1d_63_quantized)
#define tensor_add_41 (tu2->tensor_add_41)
#define tensor_leaky_relu_20_quantized (tu2->tensor_leaky_relu_20_quantized)
#define tensor_conv1d_67_quantized (tu2->tensor_conv1d_67_quantized)
#define tensor_conv1d_75 (tu2->tensor_conv1d_75)
#define tensor_leaky_relu_41 (tu2->tensor_leaky_relu_41)
#define tensor_conv1d_88 (tu2->tensor_conv1d_88)
#define tensor_add_45 (tu2->tensor_add_45)
#define tensor_add_49 (tu2->tensor_add_49)
#define tensor_slice_62 (tu2->tensor_slice_62)
#define tensor_mul_16 (tu2->tensor_mul_16)
#define tensor_mul_17 (tu2->tensor_mul_17)
#define tensor_convolution_1 (tu2->tensor_convolution_1)
#define tensor_conv1d_quantized (tu3->tensor_conv1d_quantized)
#define tensor_conv1d_3_quantized (tu3->tensor_conv1d_3_quantized)
#define tensor_conv1d_4_quantized (tu3->tensor_conv1d_4_quantized)
#define tensor_add_2 (tu3->tensor_add_2)
#define tensor_conv1d_7_quantized (tu3->tensor_conv1d_7_quantized)
#define tensor_conv1d_8_quantized (tu3->tensor_conv1d_8_quantized)
#define tensor_conv1d_9_quantized (tu3->tensor_conv1d_9_quantized)
#define tensor_conv1d_10_quantized (tu3->tensor_conv1d_10_quantized)
#define tensor_conv1d_13_quantized (tu3->tensor_conv1d_13_quantized)
#define tensor_conv1d_14_quantized (tu3->tensor_conv1d_14_quantized)
#define tensor_add_9 (tu3->tensor_add_9)
#define tensor_conv1d_17_quantized (tu3->tensor_conv1d_17_quantized)
#define tensor_conv1d_18_quantized (tu3->tensor_conv1d_18_quantized)
#define tensor_conv1d_19_quantized (tu3->tensor_conv1d_19_quantized)
#define tensor_conv1d_20_quantized (tu3->tensor_conv1d_20_quantized)
#define tensor_conv1d_23_quantized (tu3->tensor_conv1d_23_quantized)
#define tensor_conv1d_24_quantized (tu3->tensor_conv1d_24_quantized)
#define tensor_add_16 (tu3->tensor_add_16)
#define tensor_conv1d_27_quantized (tu3->tensor_conv1d_27_quantized)
#define tensor_conv1d_28_quantized (tu3->tensor_conv1d_28_quantized)
#define tensor_conv1d_29_quantized (tu3->tensor_conv1d_29_quantized)
#define tensor_conv1d_30_quantized (tu3->tensor_conv1d_30_quantized)
#define tensor_conv1d_33_quantized (tu3->tensor_conv1d_33_quantized)
#define tensor_conv1d_34_quantized (tu3->tensor_conv1d_34_quantized)
#define tensor_add_23 (tu3->tensor_add_23)
#define tensor_conv1d_37_quantized (tu3->tensor_conv1d_37_quantized)
#define tensor_conv1d_38_quantized (tu3->tensor_conv1d_38_quantized)
#define tensor_conv1d_39_quantized (tu3->tensor_conv1d_39_quantized)
#define tensor_leaky_relu_3_quantized (tu3->tensor_leaky_relu_3_quantized)
#define tensor_leaky_relu_5_quantized (tu3->tensor_leaky_relu_5_quantized)
#define tensor_leaky_relu_10_quantized (tu3->tensor_leaky_relu_10_quantized)
#define tensor_leaky_relu_12_quantized (tu3->tensor_leaky_relu_12_quantized)
#define tensor_leaky_relu_22_quantized (tu3->tensor_leaky_relu_22_quantized)
#define tensor_conv1d_69_quantized (tu3->tensor_conv1d_69_quantized)
#define tensor_leaky_relu_24_quantized (tu3->tensor_leaky_relu_24_quantized)
#define tensor_conv1d_71_quantized (tu3->tensor_conv1d_71_quantized)
#define tensor_leaky_relu_26_quantized (tu3->tensor_leaky_relu_26_quantized)
#define tensor_conv1d_73_quantized (tu3->tensor_conv1d_73_quantized)
#define tensor_conv1d_81 (tu3->tensor_conv1d_81)
#define tensor_leaky_relu_47 (tu3->tensor_leaky_relu_47)
#define tensor_add_52 (tu3->tensor_add_52)
#define tensor_add_46 (tu3->tensor_add_46)
#define tensor_sin_1 (tu3->tensor_sin_1)
#define tensor_mul_quantized (tu4->tensor_mul_quantized)
#define tensor_slice_3__s8 (tu4->tensor_slice_3__s8)
#define tensor_mul_1_quantized (tu4->tensor_mul_1_quantized)
#define tensor_slice_7__s8 (tu4->tensor_slice_7__s8)
#define tensor_mul_2_quantized (tu4->tensor_mul_2_quantized)
#define tensor_slice_11__s8 (tu4->tensor_slice_11__s8)
#define tensor_mul_4_quantized (tu4->tensor_mul_4_quantized)
#define tensor_slice_17__s8 (tu4->tensor_slice_17__s8)
#define tensor_mul_5_quantized (tu4->tensor_mul_5_quantized)
#define tensor_slice_21__s8 (tu4->tensor_slice_21__s8)
#define tensor_mul_6_quantized (tu4->tensor_mul_6_quantized)
#define tensor_slice_25__s8 (tu4->tensor_slice_25__s8)
#define tensor_mul_8_quantized (tu4->tensor_mul_8_quantized)
#define tensor_slice_31__s8 (tu4->tensor_slice_31__s8)
#define tensor_mul_9_quantized (tu4->tensor_mul_9_quantized)
#define tensor_slice_35__s8 (tu4->tensor_slice_35__s8)
#define tensor_mul_10_quantized (tu4->tensor_mul_10_quantized)
#define tensor_slice_39__s8 (tu4->tensor_slice_39__s8)
#define tensor_mul_12_quantized (tu4->tensor_mul_12_quantized)
#define tensor_slice_45__s8 (tu4->tensor_slice_45__s8)
#define tensor_mul_13_quantized (tu4->tensor_mul_13_quantized)
#define tensor_slice_49__s8 (tu4->tensor_slice_49__s8)
#define tensor_mul_14_quantized (tu4->tensor_mul_14_quantized)
#define tensor_slice_53__s8 (tu4->tensor_slice_53__s8)
#define tensor_leaky_relu_28_quantized (tu4->tensor_leaky_relu_28_quantized)
#define tensor_add_34 (tu4->tensor_add_34)
#define tensor_add_38 (tu4->tensor_add_38)
#define tensor_conv1d_87 (tu4->tensor_conv1d_87)
#define tensor_conv1d_76 (tu4->tensor_conv1d_76)
#define tensor_add_48 (tu4->tensor_add_48)
#define tensor_conv1d_79_quantized (tu4->tensor_conv1d_79_quantized)
#define tensor_leaky_relu_45 (tu4->tensor_leaky_relu_45)
#define tensor_leaky_relu_52 (tu4->tensor_leaky_relu_52)
#define tensor_slice_4__s8 (tu5->tensor_slice_4__s8)
#define tensor_slice_18__s8 (tu5->tensor_slice_18__s8)
#define tensor_slice_32__s8 (tu5->tensor_slice_32__s8)
#define tensor_slice_46__s8 (tu5->tensor_slice_46__s8)
#define tensor_leaky_relu_17_quantized (tu5->tensor_leaky_relu_17_quantized)
#define tensor_leaky_relu_30_quantized (tu5->tensor_leaky_relu_30_quantized)
#define tensor_add_35 (tu5->tensor_add_35)
#define tensor_leaky_relu_48 (tu5->tensor_leaky_relu_48)
#define tensor_conv1d_83_quantized (tu5->tensor_conv1d_83_quantized)
#define tensor_conv1d_78 (tu5->tensor_conv1d_78)
#define tensor_leaky_relu_44_quantized (tu5->tensor_leaky_relu_44_quantized)
#define tensor_leaky_relu_51 (tu5->tensor_leaky_relu_51)
#define tensor_leaky_relu_39 (tu5->tensor_leaky_relu_39)
#define tensor_conv1d_86 (tu5->tensor_conv1d_86)
#define tensor_add_quantized (tu6->tensor_add_quantized)
#define tensor_slice_8__s8 (tu6->tensor_slice_8__s8)
#define tensor_add_7_quantized (tu6->tensor_add_7_quantized)
#define tensor_slice_22__s8 (tu6->tensor_slice_22__s8)
#define tensor_add_14_quantized (tu6->tensor_add_14_quantized)
#define tensor_slice_36__s8 (tu6->tensor_slice_36__s8)
#define tensor_add_21_quantized (tu6->tensor_add_21_quantized)
#define tensor_slice_50__s8 (tu6->tensor_slice_50__s8)
#define tensor_leaky_relu_23_quantized (tu6->tensor_leaky_relu_23_quantized)
#define tensor_conv1d_59_quantized (tu6->tensor_conv1d_59_quantized)
#define tensor_leaky_relu_25_quantized (tu6->tensor_leaky_relu_25_quantized)
#define tensor_leaky_relu_32_quantized (tu6->tensor_leaky_relu_32_quantized)
#define tensor_leaky_relu_33 (tu6->tensor_leaky_relu_33)
#define tensor_leaky_relu_36_quantized (tu6->tensor_leaky_relu_36_quantized)
#define tensor_leaky_relu_49 (tu6->tensor_leaky_relu_49)
#define tensor_leaky_relu_37 (tu6->tensor_leaky_relu_37)
#define tensor_conv1d_84 (tu6->tensor_conv1d_84)
#define tensor_conv1d_85_quantized (tu6->tensor_conv1d_85_quantized)
#define tensor_conv1d_80 (tu6->tensor_conv1d_80)
#define tensor_add_2_quantized (tu7->tensor_add_2_quantized)
#define tensor_slice_12__s8 (tu7->tensor_slice_12__s8)
#define tensor_add_9_quantized (tu7->tensor_add_9_quantized)
#define tensor_slice_26__s8 (tu7->tensor_slice_26__s8)
#define tensor_add_16_quantized (tu7->tensor_add_16_quantized)
#define tensor_slice_40__s8 (tu7->tensor_slice_40__s8)
#define tensor_add_23_quantized (tu7->tensor_add_23_quantized)
#define tensor_slice_54__s8 (tu7->tensor_slice_54__s8)
#define tensor_leaky_relu_29_quantized (tu7->tensor_leaky_relu_29_quantized)
#define tensor_leaky_relu_19_quantized (tu7->tensor_leaky_relu_19_quantized)
#define tensor_leaky_relu_42_quantized (tu7->tensor_leaky_relu_42_quantized)
#define tensor_leaky_relu_50_quantized (tu7->tensor_leaky_relu_50_quantized)
#define tensor_leaky_relu_38_quantized (tu7->tensor_leaky_relu_38_quantized)

int activations_init(void);
void activations_free(void);

#ifdef __cplusplus
}
#endif
