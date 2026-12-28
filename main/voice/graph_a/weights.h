// Auto-generated weight declarations (int8 NHWC). Do not edit.
#pragma once
#include <stdint.h>

#ifndef WEIGHTS_FLASH
#define WEIGHTS_FLASH
#endif

extern const float __attribute__((aligned(16))) w_enc_p_proj_bias[256] WEIGHTS_FLASH;
extern const float __attribute__((aligned(16))) w_dp_conv_1_bias[256] WEIGHTS_FLASH;
extern const float __attribute__((aligned(16))) w_dp_conv_2_bias[256] WEIGHTS_FLASH;
extern const float __attribute__((aligned(16))) w_dp_proj_weight[1][256][1] WEIGHTS_FLASH;
extern const float __attribute__((aligned(16))) w_dp_proj_bias[1] WEIGHTS_FLASH;
extern const float __attribute__((aligned(16))) w_enc_p_emb_weight[178][96] WEIGHTS_FLASH;
extern const float __attribute__((aligned(16))) w_enc_p_proj_weight[256][96][1] WEIGHTS_FLASH;
extern const float __attribute__((aligned(16))) w_dp_conv_1_weight[256][96][3] WEIGHTS_FLASH;
extern const float __attribute__((aligned(16))) w_dp_conv_2_weight[256][256][3] WEIGHTS_FLASH;
extern const float __attribute__((aligned(16))) w_transpose_15[1][1][48][255] WEIGHTS_FLASH;
extern const float __attribute__((aligned(16))) w_unsqueeze_3[1][1][255][48] WEIGHTS_FLASH;
extern const float __attribute__((aligned(16))) w_unsqueeze_5[1][1][255][48] WEIGHTS_FLASH;
extern const float __attribute__((aligned(16))) w_transpose_5[1][1][48][255] WEIGHTS_FLASH;
extern const float __attribute__((aligned(16))) w_transpose_25[1][1][48][255] WEIGHTS_FLASH;
extern const float __attribute__((aligned(16))) w_unsqueeze_7[1][1][255][48] WEIGHTS_FLASH;
extern const int8_t __attribute__((aligned(16))) w_enc_p_encoder_attn_layers_0_conv_q_weight_quantized[96][96][1] WEIGHTS_FLASH;
extern const int32_t __attribute__((aligned(16))) w_enc_p_encoder_attn_layers_0_conv_q_bias_quantized[96] WEIGHTS_FLASH;
extern const int8_t __attribute__((aligned(16))) w_enc_p_encoder_attn_layers_0_conv_k_weight_quantized[96][96][1] WEIGHTS_FLASH;
extern const int32_t __attribute__((aligned(16))) w_enc_p_encoder_attn_layers_0_conv_k_bias_quantized[96] WEIGHTS_FLASH;
extern const int8_t __attribute__((aligned(16))) w_enc_p_encoder_attn_layers_0_conv_v_weight_quantized[96][96][1] WEIGHTS_FLASH;
extern const int32_t __attribute__((aligned(16))) w_enc_p_encoder_attn_layers_0_conv_v_bias_quantized[96] WEIGHTS_FLASH;
extern const int8_t __attribute__((aligned(16))) w_enc_p_encoder_attn_layers_0_conv_o_weight_quantized[96][96][1] WEIGHTS_FLASH;
extern const int32_t __attribute__((aligned(16))) w_enc_p_encoder_attn_layers_0_conv_o_bias_quantized[96] WEIGHTS_FLASH;
extern const int8_t __attribute__((aligned(16))) w_enc_p_encoder_ffn_layers_0_conv_1_weight_quantized[384][96][3] WEIGHTS_FLASH;
extern const int32_t __attribute__((aligned(16))) w_enc_p_encoder_ffn_layers_0_conv_1_bias_quantized[384] WEIGHTS_FLASH;
extern const int8_t __attribute__((aligned(16))) w_enc_p_encoder_ffn_layers_0_conv_2_weight_quantized[96][384][3] WEIGHTS_FLASH;
extern const int32_t __attribute__((aligned(16))) w_enc_p_encoder_ffn_layers_0_conv_2_bias_quantized[96] WEIGHTS_FLASH;
extern const int8_t __attribute__((aligned(16))) w_enc_p_encoder_attn_layers_1_conv_q_weight_quantized[96][96][1] WEIGHTS_FLASH;
extern const int32_t __attribute__((aligned(16))) w_enc_p_encoder_attn_layers_1_conv_q_bias_quantized[96] WEIGHTS_FLASH;
extern const int8_t __attribute__((aligned(16))) w_enc_p_encoder_attn_layers_1_conv_k_weight_quantized[96][96][1] WEIGHTS_FLASH;
extern const int32_t __attribute__((aligned(16))) w_enc_p_encoder_attn_layers_1_conv_k_bias_quantized[96] WEIGHTS_FLASH;
extern const int8_t __attribute__((aligned(16))) w_enc_p_encoder_attn_layers_1_conv_v_weight_quantized[96][96][1] WEIGHTS_FLASH;
extern const int32_t __attribute__((aligned(16))) w_enc_p_encoder_attn_layers_1_conv_v_bias_quantized[96] WEIGHTS_FLASH;
extern const int8_t __attribute__((aligned(16))) w_enc_p_encoder_attn_layers_1_conv_o_weight_quantized[96][96][1] WEIGHTS_FLASH;
extern const int32_t __attribute__((aligned(16))) w_enc_p_encoder_attn_layers_1_conv_o_bias_quantized[96] WEIGHTS_FLASH;
extern const int8_t __attribute__((aligned(16))) w_enc_p_encoder_ffn_layers_1_conv_1_weight_quantized[384][96][3] WEIGHTS_FLASH;
extern const int32_t __attribute__((aligned(16))) w_enc_p_encoder_ffn_layers_1_conv_1_bias_quantized[384] WEIGHTS_FLASH;
extern const int8_t __attribute__((aligned(16))) w_enc_p_encoder_ffn_layers_1_conv_2_weight_quantized[96][384][3] WEIGHTS_FLASH;
extern const int32_t __attribute__((aligned(16))) w_enc_p_encoder_ffn_layers_1_conv_2_bias_quantized[96] WEIGHTS_FLASH;
extern const int8_t __attribute__((aligned(16))) w_enc_p_encoder_attn_layers_2_conv_q_weight_quantized[96][96][1] WEIGHTS_FLASH;
extern const int32_t __attribute__((aligned(16))) w_enc_p_encoder_attn_layers_2_conv_q_bias_quantized[96] WEIGHTS_FLASH;
extern const int8_t __attribute__((aligned(16))) w_enc_p_encoder_attn_layers_2_conv_k_weight_quantized[96][96][1] WEIGHTS_FLASH;
extern const int32_t __attribute__((aligned(16))) w_enc_p_encoder_attn_layers_2_conv_k_bias_quantized[96] WEIGHTS_FLASH;
extern const int8_t __attribute__((aligned(16))) w_enc_p_encoder_attn_layers_2_conv_v_weight_quantized[96][96][1] WEIGHTS_FLASH;
extern const int32_t __attribute__((aligned(16))) w_enc_p_encoder_attn_layers_2_conv_v_bias_quantized[96] WEIGHTS_FLASH;
extern const int8_t __attribute__((aligned(16))) w_enc_p_encoder_attn_layers_2_conv_o_weight_quantized[96][96][1] WEIGHTS_FLASH;
extern const int32_t __attribute__((aligned(16))) w_enc_p_encoder_attn_layers_2_conv_o_bias_quantized[96] WEIGHTS_FLASH;
extern const int8_t __attribute__((aligned(16))) w_enc_p_encoder_ffn_layers_2_conv_1_weight_quantized[384][96][3] WEIGHTS_FLASH;
extern const int32_t __attribute__((aligned(16))) w_enc_p_encoder_ffn_layers_2_conv_1_bias_quantized[384] WEIGHTS_FLASH;
extern const int8_t __attribute__((aligned(16))) w_enc_p_encoder_ffn_layers_2_conv_2_weight_quantized[96][384][3] WEIGHTS_FLASH;
extern const int32_t __attribute__((aligned(16))) w_enc_p_encoder_ffn_layers_2_conv_2_bias_quantized[96] WEIGHTS_FLASH;

// 51 constant tensors
