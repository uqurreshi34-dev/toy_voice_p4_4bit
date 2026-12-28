// Made by tools/make_voice_tables.py. Do not edit. Where each of the voice's tables lies: the same order and gaps as
// in knowledge/voice.bin, which is unpacked over all of this when the toy starts.
    .section .ext_ram.bss.voice_tables, "aw", @nobits
    .balign 128
    .globl voice_tables
voice_tables:
    .balign 16
    .globl ga_w_enc_p_proj_bias
ga_w_enc_p_proj_bias:
    .skip 1024
    .balign 16
    .globl ga_w_dp_conv_1_bias
ga_w_dp_conv_1_bias:
    .skip 1024
    .balign 16
    .globl ga_w_dp_conv_2_bias
ga_w_dp_conv_2_bias:
    .skip 1024
    .balign 16
    .globl ga_w_dp_proj_weight
ga_w_dp_proj_weight:
    .skip 1024
    .balign 16
    .globl ga_w_dp_proj_bias
ga_w_dp_proj_bias:
    .skip 4
    .balign 16
    .globl ga_w_enc_p_emb_weight
ga_w_enc_p_emb_weight:
    .skip 68352
    .balign 16
    .globl ga_w_enc_p_proj_weight
ga_w_enc_p_proj_weight:
    .skip 98304
    .balign 16
    .globl ga_w_dp_conv_1_weight
ga_w_dp_conv_1_weight:
    .skip 294912
    .balign 16
    .globl ga_w_dp_conv_2_weight
ga_w_dp_conv_2_weight:
    .skip 786432
    .balign 16
    .globl ga_w_transpose_15
ga_w_transpose_15:
    .skip 48960
    .balign 16
    .globl ga_w_unsqueeze_3
ga_w_unsqueeze_3:
    .skip 48960
    .balign 16
    .globl ga_w_unsqueeze_5
ga_w_unsqueeze_5:
    .skip 48960
    .balign 16
    .globl ga_w_transpose_5
ga_w_transpose_5:
    .skip 48960
    .balign 16
    .globl ga_w_transpose_25
ga_w_transpose_25:
    .skip 48960
    .balign 16
    .globl ga_w_unsqueeze_7
ga_w_unsqueeze_7:
    .skip 48960
    .balign 16
    .globl ga_w_enc_p_encoder_attn_layers_0_conv_q_weight_quantized
ga_w_enc_p_encoder_attn_layers_0_conv_q_weight_quantized:
    .skip 9216
    .balign 16
    .globl ga_w_enc_p_encoder_attn_layers_0_conv_q_bias_quantized
ga_w_enc_p_encoder_attn_layers_0_conv_q_bias_quantized:
    .skip 384
    .balign 16
    .globl ga_w_enc_p_encoder_attn_layers_0_conv_k_weight_quantized
ga_w_enc_p_encoder_attn_layers_0_conv_k_weight_quantized:
    .skip 9216
    .balign 16
    .globl ga_w_enc_p_encoder_attn_layers_0_conv_k_bias_quantized
ga_w_enc_p_encoder_attn_layers_0_conv_k_bias_quantized:
    .skip 384
    .balign 16
    .globl ga_w_enc_p_encoder_attn_layers_0_conv_v_weight_quantized
ga_w_enc_p_encoder_attn_layers_0_conv_v_weight_quantized:
    .skip 9216
    .balign 16
    .globl ga_w_enc_p_encoder_attn_layers_0_conv_v_bias_quantized
ga_w_enc_p_encoder_attn_layers_0_conv_v_bias_quantized:
    .skip 384
    .balign 16
    .globl ga_w_enc_p_encoder_attn_layers_0_conv_o_weight_quantized
ga_w_enc_p_encoder_attn_layers_0_conv_o_weight_quantized:
    .skip 9216
    .balign 16
    .globl ga_w_enc_p_encoder_attn_layers_0_conv_o_bias_quantized
ga_w_enc_p_encoder_attn_layers_0_conv_o_bias_quantized:
    .skip 384
    .balign 16
    .globl ga_w_enc_p_encoder_ffn_layers_0_conv_1_weight_quantized
ga_w_enc_p_encoder_ffn_layers_0_conv_1_weight_quantized:
    .skip 110592
    .balign 16
    .globl ga_w_enc_p_encoder_ffn_layers_0_conv_1_bias_quantized
ga_w_enc_p_encoder_ffn_layers_0_conv_1_bias_quantized:
    .skip 1536
    .balign 16
    .globl ga_w_enc_p_encoder_ffn_layers_0_conv_2_weight_quantized
ga_w_enc_p_encoder_ffn_layers_0_conv_2_weight_quantized:
    .skip 110592
    .balign 16
    .globl ga_w_enc_p_encoder_ffn_layers_0_conv_2_bias_quantized
ga_w_enc_p_encoder_ffn_layers_0_conv_2_bias_quantized:
    .skip 384
    .balign 16
    .globl ga_w_enc_p_encoder_attn_layers_1_conv_q_weight_quantized
ga_w_enc_p_encoder_attn_layers_1_conv_q_weight_quantized:
    .skip 9216
    .balign 16
    .globl ga_w_enc_p_encoder_attn_layers_1_conv_q_bias_quantized
ga_w_enc_p_encoder_attn_layers_1_conv_q_bias_quantized:
    .skip 384
    .balign 16
    .globl ga_w_enc_p_encoder_attn_layers_1_conv_k_weight_quantized
ga_w_enc_p_encoder_attn_layers_1_conv_k_weight_quantized:
    .skip 9216
    .balign 16
    .globl ga_w_enc_p_encoder_attn_layers_1_conv_k_bias_quantized
ga_w_enc_p_encoder_attn_layers_1_conv_k_bias_quantized:
    .skip 384
    .balign 16
    .globl ga_w_enc_p_encoder_attn_layers_1_conv_v_weight_quantized
ga_w_enc_p_encoder_attn_layers_1_conv_v_weight_quantized:
    .skip 9216
    .balign 16
    .globl ga_w_enc_p_encoder_attn_layers_1_conv_v_bias_quantized
ga_w_enc_p_encoder_attn_layers_1_conv_v_bias_quantized:
    .skip 384
    .balign 16
    .globl ga_w_enc_p_encoder_attn_layers_1_conv_o_weight_quantized
ga_w_enc_p_encoder_attn_layers_1_conv_o_weight_quantized:
    .skip 9216
    .balign 16
    .globl ga_w_enc_p_encoder_attn_layers_1_conv_o_bias_quantized
ga_w_enc_p_encoder_attn_layers_1_conv_o_bias_quantized:
    .skip 384
    .balign 16
    .globl ga_w_enc_p_encoder_ffn_layers_1_conv_1_weight_quantized
ga_w_enc_p_encoder_ffn_layers_1_conv_1_weight_quantized:
    .skip 110592
    .balign 16
    .globl ga_w_enc_p_encoder_ffn_layers_1_conv_1_bias_quantized
ga_w_enc_p_encoder_ffn_layers_1_conv_1_bias_quantized:
    .skip 1536
    .balign 16
    .globl ga_w_enc_p_encoder_ffn_layers_1_conv_2_weight_quantized
ga_w_enc_p_encoder_ffn_layers_1_conv_2_weight_quantized:
    .skip 110592
    .balign 16
    .globl ga_w_enc_p_encoder_ffn_layers_1_conv_2_bias_quantized
ga_w_enc_p_encoder_ffn_layers_1_conv_2_bias_quantized:
    .skip 384
    .balign 16
    .globl ga_w_enc_p_encoder_attn_layers_2_conv_q_weight_quantized
ga_w_enc_p_encoder_attn_layers_2_conv_q_weight_quantized:
    .skip 9216
    .balign 16
    .globl ga_w_enc_p_encoder_attn_layers_2_conv_q_bias_quantized
ga_w_enc_p_encoder_attn_layers_2_conv_q_bias_quantized:
    .skip 384
    .balign 16
    .globl ga_w_enc_p_encoder_attn_layers_2_conv_k_weight_quantized
ga_w_enc_p_encoder_attn_layers_2_conv_k_weight_quantized:
    .skip 9216
    .balign 16
    .globl ga_w_enc_p_encoder_attn_layers_2_conv_k_bias_quantized
ga_w_enc_p_encoder_attn_layers_2_conv_k_bias_quantized:
    .skip 384
    .balign 16
    .globl ga_w_enc_p_encoder_attn_layers_2_conv_v_weight_quantized
ga_w_enc_p_encoder_attn_layers_2_conv_v_weight_quantized:
    .skip 9216
    .balign 16
    .globl ga_w_enc_p_encoder_attn_layers_2_conv_v_bias_quantized
ga_w_enc_p_encoder_attn_layers_2_conv_v_bias_quantized:
    .skip 384
    .balign 16
    .globl ga_w_enc_p_encoder_attn_layers_2_conv_o_weight_quantized
ga_w_enc_p_encoder_attn_layers_2_conv_o_weight_quantized:
    .skip 9216
    .balign 16
    .globl ga_w_enc_p_encoder_attn_layers_2_conv_o_bias_quantized
ga_w_enc_p_encoder_attn_layers_2_conv_o_bias_quantized:
    .skip 384
    .balign 16
    .globl ga_w_enc_p_encoder_ffn_layers_2_conv_1_weight_quantized
ga_w_enc_p_encoder_ffn_layers_2_conv_1_weight_quantized:
    .skip 110592
    .balign 16
    .globl ga_w_enc_p_encoder_ffn_layers_2_conv_1_bias_quantized
ga_w_enc_p_encoder_ffn_layers_2_conv_1_bias_quantized:
    .skip 1536
    .balign 16
    .globl ga_w_enc_p_encoder_ffn_layers_2_conv_2_weight_quantized
ga_w_enc_p_encoder_ffn_layers_2_conv_2_weight_quantized:
    .skip 110592
    .balign 16
    .globl ga_w_enc_p_encoder_ffn_layers_2_conv_2_bias_quantized
ga_w_enc_p_encoder_ffn_layers_2_conv_2_bias_quantized:
    .skip 384
    .balign 16
    .globl w_dec_dec_resblocks_9_convs1_0_bias
w_dec_dec_resblocks_9_convs1_0_bias:
    .skip 48
    .balign 16
    .globl w_dec_dec_resblocks_9_convs1_0_weight
w_dec_dec_resblocks_9_convs1_0_weight:
    .skip 1728
    .balign 16
    .globl w_dec_dec_resblocks_9_convs2_0_bias
w_dec_dec_resblocks_9_convs2_0_bias:
    .skip 48
    .balign 16
    .globl w_dec_dec_resblocks_9_convs2_0_weight
w_dec_dec_resblocks_9_convs2_0_weight:
    .skip 1728
    .balign 16
    .globl w_dec_dec_resblocks_9_convs2_1_bias
w_dec_dec_resblocks_9_convs2_1_bias:
    .skip 48
    .balign 16
    .globl w_dec_dec_resblocks_9_convs2_1_weight
w_dec_dec_resblocks_9_convs2_1_weight:
    .skip 1728
    .balign 16
    .globl w_dec_dec_resblocks_9_convs2_2_bias
w_dec_dec_resblocks_9_convs2_2_bias:
    .skip 48
    .balign 16
    .globl w_dec_dec_resblocks_9_convs2_2_weight
w_dec_dec_resblocks_9_convs2_2_weight:
    .skip 1728
    .balign 16
    .globl w_dec_dec_resblocks_10_convs1_0_bias
w_dec_dec_resblocks_10_convs1_0_bias:
    .skip 48
    .balign 16
    .globl w_dec_dec_resblocks_10_convs1_0_weight
w_dec_dec_resblocks_10_convs1_0_weight:
    .skip 4032
    .balign 16
    .globl w_dec_dec_resblocks_10_convs2_0_bias
w_dec_dec_resblocks_10_convs2_0_bias:
    .skip 48
    .balign 16
    .globl w_dec_dec_resblocks_10_convs2_0_weight
w_dec_dec_resblocks_10_convs2_0_weight:
    .skip 4032
    .balign 16
    .globl w_dec_dec_resblocks_10_convs2_1_bias
w_dec_dec_resblocks_10_convs2_1_bias:
    .skip 48
    .balign 16
    .globl w_dec_dec_resblocks_10_convs2_1_weight
w_dec_dec_resblocks_10_convs2_1_weight:
    .skip 4032
    .balign 16
    .globl w_dec_dec_resblocks_10_convs2_2_bias
w_dec_dec_resblocks_10_convs2_2_bias:
    .skip 48
    .balign 16
    .globl w_dec_dec_resblocks_10_convs2_2_weight
w_dec_dec_resblocks_10_convs2_2_weight:
    .skip 4032
    .balign 16
    .globl w_dec_dec_resblocks_11_convs1_0_bias
w_dec_dec_resblocks_11_convs1_0_bias:
    .skip 48
    .balign 16
    .globl w_dec_dec_resblocks_11_convs1_0_weight
w_dec_dec_resblocks_11_convs1_0_weight:
    .skip 6336
    .balign 16
    .globl w_dec_dec_resblocks_11_convs1_1_bias
w_dec_dec_resblocks_11_convs1_1_bias:
    .skip 48
    .balign 16
    .globl w_dec_dec_resblocks_11_convs1_1_weight
w_dec_dec_resblocks_11_convs1_1_weight:
    .skip 6336
    .balign 16
    .globl w_dec_dec_resblocks_11_convs2_0_bias
w_dec_dec_resblocks_11_convs2_0_bias:
    .skip 48
    .balign 16
    .globl w_dec_dec_resblocks_11_convs2_0_weight
w_dec_dec_resblocks_11_convs2_0_weight:
    .skip 6336
    .balign 16
    .globl w_dec_dec_resblocks_11_convs2_1_bias
w_dec_dec_resblocks_11_convs2_1_bias:
    .skip 48
    .balign 16
    .globl w_dec_dec_resblocks_11_convs2_1_weight
w_dec_dec_resblocks_11_convs2_1_weight:
    .skip 6336
    .balign 16
    .globl w_dec_dec_resblocks_11_convs2_2_bias
w_dec_dec_resblocks_11_convs2_2_bias:
    .skip 48
    .balign 16
    .globl w_dec_dec_resblocks_11_convs2_2_weight
w_dec_dec_resblocks_11_convs2_2_weight:
    .skip 6336
    .balign 16
    .globl w_dec_dec_subband_conv_post_bias
w_dec_dec_subband_conv_post_bias:
    .skip 288
    .balign 16
    .globl w_dec_dec_subband_conv_post_weight
w_dec_dec_subband_conv_post_weight:
    .skip 24192
    .balign 16
    .globl w_dec_ps_ups_2_conv_weight
w_dec_ps_ups_2_conv_weight:
    .skip 36864
    .balign 16
    .globl w_dec_ps_ups_2_conv_bias
w_dec_ps_ups_2_conv_bias:
    .skip 192
    .balign 16
    .globl w_dec_ps_ups_3_conv_weight
w_dec_ps_ups_3_conv_weight:
    .skip 9216
    .balign 16
    .globl w_dec_ps_ups_3_conv_bias
w_dec_ps_ups_3_conv_bias:
    .skip 96
    .balign 16
    .globl w_dec_synthesis_filter
w_dec_synthesis_filter:
    .skip 1008
    .balign 16
    .globl w_dec_istft_kr
w_dec_istft_kr:
    .skip 576
    .balign 16
    .globl w_dec_istft_ki
w_dec_istft_ki:
    .skip 576
    .balign 16
    .globl w_dec_istft_lifted_tensor_0
w_dec_istft_lifted_tensor_0:
    .skip 24640
    .balign 16
    .globl w_zeros_like
w_zeros_like:
    .skip 36864
    .balign 16
    .globl w_zeros_like_1
w_zeros_like_1:
    .skip 36864
    .balign 16
    .globl w_zeros_like_2
w_zeros_like_2:
    .skip 36864
    .balign 16
    .globl w_zeros_like_3
w_zeros_like_3:
    .skip 36864
    .balign 16
    .globl w_mul_20
w_mul_20:
    .skip 256
    .balign 16
    .globl w_flow_flow_flows_6_pre_weight_quantized
w_flow_flow_flows_6_pre_weight_quantized:
    .skip 6144
    .balign 16
    .globl w_flow_flow_flows_6_pre_bias_quantized
w_flow_flow_flows_6_pre_bias_quantized:
    .skip 384
    .balign 16
    .globl w_flow_flow_flows_6_enc_in_layers_0_weight_quantized
w_flow_flow_flows_6_enc_in_layers_0_weight_quantized:
    .skip 92160
    .balign 16
    .globl w_flow_flow_flows_6_enc_in_layers_0_bias_quantized
w_flow_flow_flows_6_enc_in_layers_0_bias_quantized:
    .skip 768
    .balign 16
    .globl w_flow_flow_flows_6_enc_res_skip_layers_0_weight_quantized
w_flow_flow_flows_6_enc_res_skip_layers_0_weight_quantized:
    .skip 18432
    .balign 16
    .globl w_flow_flow_flows_6_enc_res_skip_layers_0_bias_quantized
w_flow_flow_flows_6_enc_res_skip_layers_0_bias_quantized:
    .skip 768
    .balign 16
    .globl w_flow_flow_flows_6_enc_in_layers_1_weight_quantized
w_flow_flow_flows_6_enc_in_layers_1_weight_quantized:
    .skip 92160
    .balign 16
    .globl w_flow_flow_flows_6_enc_in_layers_1_bias_quantized
w_flow_flow_flows_6_enc_in_layers_1_bias_quantized:
    .skip 768
    .balign 16
    .globl w_flow_flow_flows_6_enc_res_skip_layers_1_weight_quantized
w_flow_flow_flows_6_enc_res_skip_layers_1_weight_quantized:
    .skip 18432
    .balign 16
    .globl w_flow_flow_flows_6_enc_res_skip_layers_1_bias_quantized
w_flow_flow_flows_6_enc_res_skip_layers_1_bias_quantized:
    .skip 768
    .balign 16
    .globl w_flow_flow_flows_6_enc_in_layers_2_weight_quantized
w_flow_flow_flows_6_enc_in_layers_2_weight_quantized:
    .skip 92160
    .balign 16
    .globl w_flow_flow_flows_6_enc_in_layers_2_bias_quantized
w_flow_flow_flows_6_enc_in_layers_2_bias_quantized:
    .skip 768
    .balign 16
    .globl w_flow_flow_flows_6_enc_res_skip_layers_2_weight_quantized
w_flow_flow_flows_6_enc_res_skip_layers_2_weight_quantized:
    .skip 18432
    .balign 16
    .globl w_flow_flow_flows_6_enc_res_skip_layers_2_bias_quantized
w_flow_flow_flows_6_enc_res_skip_layers_2_bias_quantized:
    .skip 768
    .balign 16
    .globl w_flow_flow_flows_6_enc_in_layers_3_weight_quantized
w_flow_flow_flows_6_enc_in_layers_3_weight_quantized:
    .skip 92160
    .balign 16
    .globl w_flow_flow_flows_6_enc_in_layers_3_bias_quantized
w_flow_flow_flows_6_enc_in_layers_3_bias_quantized:
    .skip 768
    .balign 16
    .globl w_flow_flow_flows_6_enc_res_skip_layers_3_weight_quantized
w_flow_flow_flows_6_enc_res_skip_layers_3_weight_quantized:
    .skip 9216
    .balign 16
    .globl w_flow_flow_flows_6_enc_res_skip_layers_3_bias_quantized
w_flow_flow_flows_6_enc_res_skip_layers_3_bias_quantized:
    .skip 384
    .balign 16
    .globl w_flow_flow_flows_6_post_weight_quantized
w_flow_flow_flows_6_post_weight_quantized:
    .skip 6144
    .balign 16
    .globl w_flow_flow_flows_6_post_bias_quantized
w_flow_flow_flows_6_post_bias_quantized:
    .skip 256
    .balign 16
    .globl w_flow_flow_flows_4_pre_weight_quantized
w_flow_flow_flows_4_pre_weight_quantized:
    .skip 6144
    .balign 16
    .globl w_flow_flow_flows_4_pre_bias_quantized
w_flow_flow_flows_4_pre_bias_quantized:
    .skip 384
    .balign 16
    .globl w_flow_flow_flows_4_enc_in_layers_0_weight_quantized
w_flow_flow_flows_4_enc_in_layers_0_weight_quantized:
    .skip 92160
    .balign 16
    .globl w_flow_flow_flows_4_enc_in_layers_0_bias_quantized
w_flow_flow_flows_4_enc_in_layers_0_bias_quantized:
    .skip 768
    .balign 16
    .globl w_flow_flow_flows_4_enc_res_skip_layers_0_weight_quantized
w_flow_flow_flows_4_enc_res_skip_layers_0_weight_quantized:
    .skip 18432
    .balign 16
    .globl w_flow_flow_flows_4_enc_res_skip_layers_0_bias_quantized
w_flow_flow_flows_4_enc_res_skip_layers_0_bias_quantized:
    .skip 768
    .balign 16
    .globl w_flow_flow_flows_4_enc_in_layers_1_weight_quantized
w_flow_flow_flows_4_enc_in_layers_1_weight_quantized:
    .skip 92160
    .balign 16
    .globl w_flow_flow_flows_4_enc_in_layers_1_bias_quantized
w_flow_flow_flows_4_enc_in_layers_1_bias_quantized:
    .skip 768
    .balign 16
    .globl w_flow_flow_flows_4_enc_res_skip_layers_1_weight_quantized
w_flow_flow_flows_4_enc_res_skip_layers_1_weight_quantized:
    .skip 18432
    .balign 16
    .globl w_flow_flow_flows_4_enc_res_skip_layers_1_bias_quantized
w_flow_flow_flows_4_enc_res_skip_layers_1_bias_quantized:
    .skip 768
    .balign 16
    .globl w_flow_flow_flows_4_enc_in_layers_2_weight_quantized
w_flow_flow_flows_4_enc_in_layers_2_weight_quantized:
    .skip 92160
    .balign 16
    .globl w_flow_flow_flows_4_enc_in_layers_2_bias_quantized
w_flow_flow_flows_4_enc_in_layers_2_bias_quantized:
    .skip 768
    .balign 16
    .globl w_flow_flow_flows_4_enc_res_skip_layers_2_weight_quantized
w_flow_flow_flows_4_enc_res_skip_layers_2_weight_quantized:
    .skip 18432
    .balign 16
    .globl w_flow_flow_flows_4_enc_res_skip_layers_2_bias_quantized
w_flow_flow_flows_4_enc_res_skip_layers_2_bias_quantized:
    .skip 768
    .balign 16
    .globl w_flow_flow_flows_4_enc_in_layers_3_weight_quantized
w_flow_flow_flows_4_enc_in_layers_3_weight_quantized:
    .skip 92160
    .balign 16
    .globl w_flow_flow_flows_4_enc_in_layers_3_bias_quantized
w_flow_flow_flows_4_enc_in_layers_3_bias_quantized:
    .skip 768
    .balign 16
    .globl w_flow_flow_flows_4_enc_res_skip_layers_3_weight_quantized
w_flow_flow_flows_4_enc_res_skip_layers_3_weight_quantized:
    .skip 9216
    .balign 16
    .globl w_flow_flow_flows_4_enc_res_skip_layers_3_bias_quantized
w_flow_flow_flows_4_enc_res_skip_layers_3_bias_quantized:
    .skip 384
    .balign 16
    .globl w_flow_flow_flows_4_post_weight_quantized
w_flow_flow_flows_4_post_weight_quantized:
    .skip 6144
    .balign 16
    .globl w_flow_flow_flows_4_post_bias_quantized
w_flow_flow_flows_4_post_bias_quantized:
    .skip 256
    .balign 16
    .globl w_flow_flow_flows_2_pre_weight_quantized
w_flow_flow_flows_2_pre_weight_quantized:
    .skip 6144
    .balign 16
    .globl w_flow_flow_flows_2_pre_bias_quantized
w_flow_flow_flows_2_pre_bias_quantized:
    .skip 384
    .balign 16
    .globl w_flow_flow_flows_2_enc_in_layers_0_weight_quantized
w_flow_flow_flows_2_enc_in_layers_0_weight_quantized:
    .skip 92160
    .balign 16
    .globl w_flow_flow_flows_2_enc_in_layers_0_bias_quantized
w_flow_flow_flows_2_enc_in_layers_0_bias_quantized:
    .skip 768
    .balign 16
    .globl w_flow_flow_flows_2_enc_res_skip_layers_0_weight_quantized
w_flow_flow_flows_2_enc_res_skip_layers_0_weight_quantized:
    .skip 18432
    .balign 16
    .globl w_flow_flow_flows_2_enc_res_skip_layers_0_bias_quantized
w_flow_flow_flows_2_enc_res_skip_layers_0_bias_quantized:
    .skip 768
    .balign 16
    .globl w_flow_flow_flows_2_enc_in_layers_1_weight_quantized
w_flow_flow_flows_2_enc_in_layers_1_weight_quantized:
    .skip 92160
    .balign 16
    .globl w_flow_flow_flows_2_enc_in_layers_1_bias_quantized
w_flow_flow_flows_2_enc_in_layers_1_bias_quantized:
    .skip 768
    .balign 16
    .globl w_flow_flow_flows_2_enc_res_skip_layers_1_weight_quantized
w_flow_flow_flows_2_enc_res_skip_layers_1_weight_quantized:
    .skip 18432
    .balign 16
    .globl w_flow_flow_flows_2_enc_res_skip_layers_1_bias_quantized
w_flow_flow_flows_2_enc_res_skip_layers_1_bias_quantized:
    .skip 768
    .balign 16
    .globl w_flow_flow_flows_2_enc_in_layers_2_weight_quantized
w_flow_flow_flows_2_enc_in_layers_2_weight_quantized:
    .skip 92160
    .balign 16
    .globl w_flow_flow_flows_2_enc_in_layers_2_bias_quantized
w_flow_flow_flows_2_enc_in_layers_2_bias_quantized:
    .skip 768
    .balign 16
    .globl w_flow_flow_flows_2_enc_res_skip_layers_2_weight_quantized
w_flow_flow_flows_2_enc_res_skip_layers_2_weight_quantized:
    .skip 18432
    .balign 16
    .globl w_flow_flow_flows_2_enc_res_skip_layers_2_bias_quantized
w_flow_flow_flows_2_enc_res_skip_layers_2_bias_quantized:
    .skip 768
    .balign 16
    .globl w_flow_flow_flows_2_enc_in_layers_3_weight_quantized
w_flow_flow_flows_2_enc_in_layers_3_weight_quantized:
    .skip 92160
    .balign 16
    .globl w_flow_flow_flows_2_enc_in_layers_3_bias_quantized
w_flow_flow_flows_2_enc_in_layers_3_bias_quantized:
    .skip 768
    .balign 16
    .globl w_flow_flow_flows_2_enc_res_skip_layers_3_weight_quantized
w_flow_flow_flows_2_enc_res_skip_layers_3_weight_quantized:
    .skip 9216
    .balign 16
    .globl w_flow_flow_flows_2_enc_res_skip_layers_3_bias_quantized
w_flow_flow_flows_2_enc_res_skip_layers_3_bias_quantized:
    .skip 384
    .balign 16
    .globl w_flow_flow_flows_2_post_weight_quantized
w_flow_flow_flows_2_post_weight_quantized:
    .skip 6144
    .balign 16
    .globl w_flow_flow_flows_2_post_bias_quantized
w_flow_flow_flows_2_post_bias_quantized:
    .skip 256
    .balign 16
    .globl w_flow_flow_flows_0_pre_weight_quantized
w_flow_flow_flows_0_pre_weight_quantized:
    .skip 6144
    .balign 16
    .globl w_flow_flow_flows_0_pre_bias_quantized
w_flow_flow_flows_0_pre_bias_quantized:
    .skip 384
    .balign 16
    .globl w_flow_flow_flows_0_enc_in_layers_0_weight_quantized
w_flow_flow_flows_0_enc_in_layers_0_weight_quantized:
    .skip 92160
    .balign 16
    .globl w_flow_flow_flows_0_enc_in_layers_0_bias_quantized
w_flow_flow_flows_0_enc_in_layers_0_bias_quantized:
    .skip 768
    .balign 16
    .globl w_flow_flow_flows_0_enc_res_skip_layers_0_weight_quantized
w_flow_flow_flows_0_enc_res_skip_layers_0_weight_quantized:
    .skip 18432
    .balign 16
    .globl w_flow_flow_flows_0_enc_res_skip_layers_0_bias_quantized
w_flow_flow_flows_0_enc_res_skip_layers_0_bias_quantized:
    .skip 768
    .balign 16
    .globl w_flow_flow_flows_0_enc_in_layers_1_weight_quantized
w_flow_flow_flows_0_enc_in_layers_1_weight_quantized:
    .skip 92160
    .balign 16
    .globl w_flow_flow_flows_0_enc_in_layers_1_bias_quantized
w_flow_flow_flows_0_enc_in_layers_1_bias_quantized:
    .skip 768
    .balign 16
    .globl w_flow_flow_flows_0_enc_res_skip_layers_1_weight_quantized
w_flow_flow_flows_0_enc_res_skip_layers_1_weight_quantized:
    .skip 18432
    .balign 16
    .globl w_flow_flow_flows_0_enc_res_skip_layers_1_bias_quantized
w_flow_flow_flows_0_enc_res_skip_layers_1_bias_quantized:
    .skip 768
    .balign 16
    .globl w_flow_flow_flows_0_enc_in_layers_2_weight_quantized
w_flow_flow_flows_0_enc_in_layers_2_weight_quantized:
    .skip 92160
    .balign 16
    .globl w_flow_flow_flows_0_enc_in_layers_2_bias_quantized
w_flow_flow_flows_0_enc_in_layers_2_bias_quantized:
    .skip 768
    .balign 16
    .globl w_flow_flow_flows_0_enc_res_skip_layers_2_weight_quantized
w_flow_flow_flows_0_enc_res_skip_layers_2_weight_quantized:
    .skip 18432
    .balign 16
    .globl w_flow_flow_flows_0_enc_res_skip_layers_2_bias_quantized
w_flow_flow_flows_0_enc_res_skip_layers_2_bias_quantized:
    .skip 768
    .balign 16
    .globl w_flow_flow_flows_0_enc_in_layers_3_weight_quantized
w_flow_flow_flows_0_enc_in_layers_3_weight_quantized:
    .skip 92160
    .balign 16
    .globl w_flow_flow_flows_0_enc_in_layers_3_bias_quantized
w_flow_flow_flows_0_enc_in_layers_3_bias_quantized:
    .skip 768
    .balign 16
    .globl w_flow_flow_flows_0_enc_res_skip_layers_3_weight_quantized
w_flow_flow_flows_0_enc_res_skip_layers_3_weight_quantized:
    .skip 9216
    .balign 16
    .globl w_flow_flow_flows_0_enc_res_skip_layers_3_bias_quantized
w_flow_flow_flows_0_enc_res_skip_layers_3_bias_quantized:
    .skip 384
    .balign 16
    .globl w_flow_flow_flows_0_post_weight_quantized
w_flow_flow_flows_0_post_weight_quantized:
    .skip 6144
    .balign 16
    .globl w_flow_flow_flows_0_post_bias_quantized
w_flow_flow_flows_0_post_bias_quantized:
    .skip 256
    .balign 16
    .globl w_dec_dec_conv_pre_weight_quantized
w_dec_dec_conv_pre_weight_quantized:
    .skip 172032
    .balign 16
    .globl w_dec_dec_conv_pre_bias_quantized
w_dec_dec_conv_pre_bias_quantized:
    .skip 768
    .balign 16
    .globl w_dec_ps_ups_0_conv_weight_quantized
w_dec_ps_ups_0_conv_weight_quantized:
    .skip 147456
    .balign 16
    .globl w_dec_ps_ups_0_conv_bias_quantized
w_dec_ps_ups_0_conv_bias_quantized:
    .skip 768
    .balign 16
    .globl w_dec_dec_resblocks_0_convs1_0_weight_quantized
w_dec_dec_resblocks_0_convs1_0_weight_quantized:
    .skip 27648
    .balign 16
    .globl w_dec_dec_resblocks_0_convs1_0_bias_quantized
w_dec_dec_resblocks_0_convs1_0_bias_quantized:
    .skip 384
    .balign 16
    .globl w_dec_dec_resblocks_0_convs2_0_weight_quantized
w_dec_dec_resblocks_0_convs2_0_weight_quantized:
    .skip 27648
    .balign 16
    .globl w_dec_dec_resblocks_0_convs2_0_bias_quantized
w_dec_dec_resblocks_0_convs2_0_bias_quantized:
    .skip 384
    .balign 16
    .globl w_dec_dec_resblocks_0_convs1_1_weight_quantized
w_dec_dec_resblocks_0_convs1_1_weight_quantized:
    .skip 27648
    .balign 16
    .globl w_dec_dec_resblocks_0_convs1_1_bias_quantized
w_dec_dec_resblocks_0_convs1_1_bias_quantized:
    .skip 384
    .balign 16
    .globl w_dec_dec_resblocks_0_convs2_1_weight_quantized
w_dec_dec_resblocks_0_convs2_1_weight_quantized:
    .skip 27648
    .balign 16
    .globl w_dec_dec_resblocks_0_convs2_1_bias_quantized
w_dec_dec_resblocks_0_convs2_1_bias_quantized:
    .skip 384
    .balign 16
    .globl w_dec_dec_resblocks_0_convs1_2_weight_quantized
w_dec_dec_resblocks_0_convs1_2_weight_quantized:
    .skip 27648
    .balign 16
    .globl w_dec_dec_resblocks_0_convs1_2_bias_quantized
w_dec_dec_resblocks_0_convs1_2_bias_quantized:
    .skip 384
    .balign 16
    .globl w_dec_dec_resblocks_0_convs2_2_weight_quantized
w_dec_dec_resblocks_0_convs2_2_weight_quantized:
    .skip 27648
    .balign 16
    .globl w_dec_dec_resblocks_0_convs2_2_bias_quantized
w_dec_dec_resblocks_0_convs2_2_bias_quantized:
    .skip 384
    .balign 16
    .globl w_dec_ps_ups_1_conv_weight_quantized
w_dec_ps_ups_1_conv_weight_quantized:
    .skip 36864
    .balign 16
    .globl w_dec_ps_ups_1_conv_bias_quantized
w_dec_ps_ups_1_conv_bias_quantized:
    .skip 384
    .balign 16
    .globl w_dec_dec_resblocks_3_convs1_0_weight_quantized
w_dec_dec_resblocks_3_convs1_0_weight_quantized:
    .skip 6912
    .balign 16
    .globl w_dec_dec_resblocks_3_convs1_0_bias_quantized
w_dec_dec_resblocks_3_convs1_0_bias_quantized:
    .skip 192
    .balign 16
    .globl w_dec_dec_resblocks_3_convs2_0_weight_quantized
w_dec_dec_resblocks_3_convs2_0_weight_quantized:
    .skip 6912
    .balign 16
    .globl w_dec_dec_resblocks_3_convs2_0_bias_quantized
w_dec_dec_resblocks_3_convs2_0_bias_quantized:
    .skip 192
    .balign 16
    .globl w_dec_dec_resblocks_3_convs1_1_weight_quantized
w_dec_dec_resblocks_3_convs1_1_weight_quantized:
    .skip 6912
    .balign 16
    .globl w_dec_dec_resblocks_3_convs1_1_bias_quantized
w_dec_dec_resblocks_3_convs1_1_bias_quantized:
    .skip 192
    .balign 16
    .globl w_dec_dec_resblocks_3_convs2_1_weight_quantized
w_dec_dec_resblocks_3_convs2_1_weight_quantized:
    .skip 6912
    .balign 16
    .globl w_dec_dec_resblocks_3_convs2_1_bias_quantized
w_dec_dec_resblocks_3_convs2_1_bias_quantized:
    .skip 192
    .balign 16
    .globl w_dec_dec_resblocks_3_convs1_2_weight_quantized
w_dec_dec_resblocks_3_convs1_2_weight_quantized:
    .skip 6912
    .balign 16
    .globl w_dec_dec_resblocks_3_convs1_2_bias_quantized
w_dec_dec_resblocks_3_convs1_2_bias_quantized:
    .skip 192
    .balign 16
    .globl w_dec_dec_resblocks_3_convs2_2_weight_quantized
w_dec_dec_resblocks_3_convs2_2_weight_quantized:
    .skip 6912
    .balign 16
    .globl w_dec_dec_resblocks_3_convs2_2_bias_quantized
w_dec_dec_resblocks_3_convs2_2_bias_quantized:
    .skip 192
    .balign 16
    .globl w_dec_dec_resblocks_6_convs1_0_weight_quantized
w_dec_dec_resblocks_6_convs1_0_weight_quantized:
    .skip 1728
    .balign 16
    .globl w_dec_dec_resblocks_6_convs1_0_bias_quantized
w_dec_dec_resblocks_6_convs1_0_bias_quantized:
    .skip 96
    .balign 16
    .globl w_dec_dec_resblocks_6_convs2_0_weight_quantized
w_dec_dec_resblocks_6_convs2_0_weight_quantized:
    .skip 1728
    .balign 16
    .globl w_dec_dec_resblocks_6_convs2_0_bias_quantized
w_dec_dec_resblocks_6_convs2_0_bias_quantized:
    .skip 96
    .balign 16
    .globl w_dec_dec_resblocks_6_convs1_1_weight_quantized
w_dec_dec_resblocks_6_convs1_1_weight_quantized:
    .skip 1728
    .balign 16
    .globl w_dec_dec_resblocks_6_convs1_1_bias_quantized
w_dec_dec_resblocks_6_convs1_1_bias_quantized:
    .skip 96
    .balign 16
    .globl w_dec_dec_resblocks_6_convs2_1_weight_quantized
w_dec_dec_resblocks_6_convs2_1_weight_quantized:
    .skip 1728
    .balign 16
    .globl w_dec_dec_resblocks_6_convs2_1_bias_quantized
w_dec_dec_resblocks_6_convs2_1_bias_quantized:
    .skip 96
    .balign 16
    .globl w_dec_dec_resblocks_6_convs1_2_weight_quantized
w_dec_dec_resblocks_6_convs1_2_weight_quantized:
    .skip 1728
    .balign 16
    .globl w_dec_dec_resblocks_6_convs1_2_bias_quantized
w_dec_dec_resblocks_6_convs1_2_bias_quantized:
    .skip 96
    .balign 16
    .globl w_dec_dec_resblocks_6_convs2_2_weight_quantized
w_dec_dec_resblocks_6_convs2_2_weight_quantized:
    .skip 1728
    .balign 16
    .globl w_dec_dec_resblocks_6_convs2_2_bias_quantized
w_dec_dec_resblocks_6_convs2_2_bias_quantized:
    .skip 96
    .balign 16
    .globl w_dec_dec_resblocks_7_convs1_0_weight_quantized
w_dec_dec_resblocks_7_convs1_0_weight_quantized:
    .skip 4032
    .balign 16
    .globl w_dec_dec_resblocks_7_convs1_0_bias_quantized
w_dec_dec_resblocks_7_convs1_0_bias_quantized:
    .skip 96
    .balign 16
    .globl w_dec_dec_resblocks_7_convs2_0_weight_quantized
w_dec_dec_resblocks_7_convs2_0_weight_quantized:
    .skip 4032
    .balign 16
    .globl w_dec_dec_resblocks_7_convs2_0_bias_quantized
w_dec_dec_resblocks_7_convs2_0_bias_quantized:
    .skip 96
    .balign 16
    .globl w_dec_dec_resblocks_7_convs1_1_weight_quantized
w_dec_dec_resblocks_7_convs1_1_weight_quantized:
    .skip 4032
    .balign 16
    .globl w_dec_dec_resblocks_7_convs1_1_bias_quantized
w_dec_dec_resblocks_7_convs1_1_bias_quantized:
    .skip 96
    .balign 16
    .globl w_dec_dec_resblocks_7_convs2_1_weight_quantized
w_dec_dec_resblocks_7_convs2_1_weight_quantized:
    .skip 4032
    .balign 16
    .globl w_dec_dec_resblocks_7_convs2_1_bias_quantized
w_dec_dec_resblocks_7_convs2_1_bias_quantized:
    .skip 96
    .balign 16
    .globl w_dec_dec_resblocks_7_convs1_2_weight_quantized
w_dec_dec_resblocks_7_convs1_2_weight_quantized:
    .skip 4032
    .balign 16
    .globl w_dec_dec_resblocks_7_convs1_2_bias_quantized
w_dec_dec_resblocks_7_convs1_2_bias_quantized:
    .skip 96
    .balign 16
    .globl w_dec_dec_resblocks_7_convs2_2_weight_quantized
w_dec_dec_resblocks_7_convs2_2_weight_quantized:
    .skip 4032
    .balign 16
    .globl w_dec_dec_resblocks_7_convs2_2_bias_quantized
w_dec_dec_resblocks_7_convs2_2_bias_quantized:
    .skip 96
    .balign 16
    .globl w_dec_dec_resblocks_8_convs1_0_weight_quantized
w_dec_dec_resblocks_8_convs1_0_weight_quantized:
    .skip 6336
    .balign 16
    .globl w_dec_dec_resblocks_8_convs1_0_bias_quantized
w_dec_dec_resblocks_8_convs1_0_bias_quantized:
    .skip 96
    .balign 16
    .globl w_dec_dec_resblocks_8_convs2_0_weight_quantized
w_dec_dec_resblocks_8_convs2_0_weight_quantized:
    .skip 6336
    .balign 16
    .globl w_dec_dec_resblocks_8_convs2_0_bias_quantized
w_dec_dec_resblocks_8_convs2_0_bias_quantized:
    .skip 96
    .balign 16
    .globl w_dec_dec_resblocks_8_convs1_1_weight_quantized
w_dec_dec_resblocks_8_convs1_1_weight_quantized:
    .skip 6336
    .balign 16
    .globl w_dec_dec_resblocks_8_convs1_1_bias_quantized
w_dec_dec_resblocks_8_convs1_1_bias_quantized:
    .skip 96
    .balign 16
    .globl w_dec_dec_resblocks_8_convs2_1_weight_quantized
w_dec_dec_resblocks_8_convs2_1_weight_quantized:
    .skip 6336
    .balign 16
    .globl w_dec_dec_resblocks_8_convs2_1_bias_quantized
w_dec_dec_resblocks_8_convs2_1_bias_quantized:
    .skip 96
    .balign 16
    .globl w_dec_dec_resblocks_8_convs1_2_weight_quantized
w_dec_dec_resblocks_8_convs1_2_weight_quantized:
    .skip 6336
    .balign 16
    .globl w_dec_dec_resblocks_8_convs1_2_bias_quantized
w_dec_dec_resblocks_8_convs1_2_bias_quantized:
    .skip 96
    .balign 16
    .globl w_dec_dec_resblocks_8_convs2_2_weight_quantized
w_dec_dec_resblocks_8_convs2_2_weight_quantized:
    .skip 6336
    .balign 16
    .globl w_dec_dec_resblocks_8_convs2_2_bias_quantized
w_dec_dec_resblocks_8_convs2_2_bias_quantized:
    .skip 96
    .balign 16
    .globl w_dec_dec_resblocks_9_convs1_1_weight_quantized
w_dec_dec_resblocks_9_convs1_1_weight_quantized:
    .skip 432
    .balign 16
    .globl w_dec_dec_resblocks_9_convs1_1_bias_quantized
w_dec_dec_resblocks_9_convs1_1_bias_quantized:
    .skip 48
    .balign 16
    .globl w_dec_dec_resblocks_9_convs1_2_weight_quantized
w_dec_dec_resblocks_9_convs1_2_weight_quantized:
    .skip 432
    .balign 16
    .globl w_dec_dec_resblocks_9_convs1_2_bias_quantized
w_dec_dec_resblocks_9_convs1_2_bias_quantized:
    .skip 48
    .balign 16
    .globl w_dec_dec_resblocks_10_convs1_1_weight_quantized
w_dec_dec_resblocks_10_convs1_1_weight_quantized:
    .skip 1008
    .balign 16
    .globl w_dec_dec_resblocks_10_convs1_1_bias_quantized
w_dec_dec_resblocks_10_convs1_1_bias_quantized:
    .skip 48
    .balign 16
    .globl w_dec_dec_resblocks_10_convs1_2_weight_quantized
w_dec_dec_resblocks_10_convs1_2_weight_quantized:
    .skip 1008
    .balign 16
    .globl w_dec_dec_resblocks_10_convs1_2_bias_quantized
w_dec_dec_resblocks_10_convs1_2_bias_quantized:
    .skip 48
    .balign 16
    .globl w_dec_dec_resblocks_11_convs1_2_weight_quantized
w_dec_dec_resblocks_11_convs1_2_weight_quantized:
    .skip 1584
    .balign 16
    .globl w_dec_dec_resblocks_11_convs1_2_bias_quantized
w_dec_dec_resblocks_11_convs1_2_bias_quantized:
    .skip 48
    .balign 16
    .globl het_lexicon_at
het_lexicon_at:
    .skip 160000
    .balign 16
    .globl het_lexicon_text
het_lexicon_text:
    .skip 334596
    .balign 16
    .globl het_lexicon_type
het_lexicon_type:
    .skip 40000
    .balign 16
    .globl het_feature_hash
het_feature_hash:
    .skip 85496
    .balign 16
    .globl het_feature_weight
het_feature_weight:
    .skip 53435
    .globl voice_tables_end
voice_tables_end:
