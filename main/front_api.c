// Made by tools/make_model_api.py from front_fast.c. Do not edit.
#include "model.h"
#include "ear_model.h"
#include "esp_cpu.h"

void run_model(void);
void op_fold_freq_windows_0(const int8_t* x, int8_t* y);
void op_fold_flatten_1(const int8_t* x, int8_t* y);

static float *input(void) { return (float *)tensor_audio_signal; }
static const float *output(void) { return (const float *)tensor__pos_enc_Mul_output_0; }

static void run_profiled(uint32_t *cycles)
{
    uint32_t t;
    t = esp_cpu_get_cycle_count(); op__pre_encode_Unsqueeze_output_0_move((float*)tensor_audio_signal, (float*)tensor__pre_encode_Unsqueeze_output_0); cycles[0] = esp_cpu_get_cycle_count() - t;
    t = esp_cpu_get_cycle_count(); op__pre_encode_conv_conv_0_Conv_output_0_chip_Pad3((float*)tensor__pre_encode_Unsqueeze_output_0, (float*)tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t3); cycles[1] = esp_cpu_get_cycle_count() - t;
    t = esp_cpu_get_cycle_count(); op__pre_encode_conv_conv_0_Conv_output_0_chip_Slice8((float*)tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t3, (float*)tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t8); cycles[2] = esp_cpu_get_cycle_count() - t;
    t = esp_cpu_get_cycle_count(); op__pre_encode_conv_conv_0_Conv_output_0_chip_Slice13((float*)tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t3, (float*)tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t13); cycles[3] = esp_cpu_get_cycle_count() - t;
    t = esp_cpu_get_cycle_count(); op__pre_encode_conv_conv_0_Conv_output_0_chip_Slice18((float*)tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t3, (float*)tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t18); cycles[4] = esp_cpu_get_cycle_count() - t;
    t = esp_cpu_get_cycle_count(); op__pre_encode_conv_conv_0_Conv_output_0_chip_Concat19((float*)tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t8, (float*)tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t13, (float*)tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t18, (float*)tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t19); cycles[5] = esp_cpu_get_cycle_count() - t;
    t = esp_cpu_get_cycle_count(); op__pre_encode_conv_conv_0_Conv_output_0_chip_t22_move((float*)tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t19, (float*)tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t22); cycles[6] = esp_cpu_get_cycle_count() - t;
    t = esp_cpu_get_cycle_count(); op__pre_encode_conv_conv_0_Conv_output_0_chip_t22_QuantizeLinear((float*)tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t22, (int8_t*)tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t22_quantized); cycles[7] = esp_cpu_get_cycle_count() - t;
    t = esp_cpu_get_cycle_count(); op__pre_encode_conv_conv_0_Conv_output_0_chip_Conv24_quant((int8_t*)tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t22_quantized, (const int8_t*)w__pre_encode_conv_conv_0_Conv_output_0_chip_c23_quantized, (const int32_t*)w_encoder_pre_encode_conv_0_bias_quantized, (int8_t*)tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t24_quantized); cycles[8] = esp_cpu_get_cycle_count() - t;
    t = esp_cpu_get_cycle_count(); op_fold_freq_windows_0((int8_t*)tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t24_quantized, (int8_t*)tensor__pre_encode_conv_conv_2_Conv_output_0_chip_t49_quantized); cycles[9] = esp_cpu_get_cycle_count() - t;
    t = esp_cpu_get_cycle_count(); op__pre_encode_conv_conv_2_Conv_output_0_chip_Conv51_quant((int8_t*)tensor__pre_encode_conv_conv_2_Conv_output_0_chip_t49_quantized, (const int8_t*)w__pre_encode_conv_conv_2_Conv_output_0_chip_c50_quantized, (const int32_t*)w_encoder_pre_encode_conv_2_bias_quantized, (int8_t*)tensor__pre_encode_conv_conv_2_Conv_output_0_chip_t51_quantized); cycles[10] = esp_cpu_get_cycle_count() - t;
    t = esp_cpu_get_cycle_count(); op_fold_flatten_1((int8_t*)tensor__pre_encode_conv_conv_2_Conv_output_0_chip_t51_quantized, (int8_t*)tensor__v_7897_chip_t57_quantized); cycles[11] = esp_cpu_get_cycle_count() - t;
    t = esp_cpu_get_cycle_count(); op__v_7897_chip_Conv59_quant((int8_t*)tensor__v_7897_chip_t57_quantized, (const int8_t*)w__v_7897_chip_c58_quantized, (const int32_t*)w_encoder_pre_encode_out_bias_quantized, (int8_t*)tensor__v_7897_chip_t59_quantized); cycles[12] = esp_cpu_get_cycle_count() - t;
    t = esp_cpu_get_cycle_count(); op__v_7897_chip_Transpose60((int8_t*)tensor__v_7897_chip_t59_quantized, (int8_t*)tensor__v_7897_chip_t60__s8); cycles[13] = esp_cpu_get_cycle_count() - t;
    t = esp_cpu_get_cycle_count(); op__pos_enc_Mul_output_0_ew((int8_t*)tensor__v_7897_chip_t60__s8, (float*)tensor__pos_enc_Mul_output_0); cycles[14] = esp_cpu_get_cycle_count() - t;
}

static const char *const step_names[] = {"op__pre_encode_Unsqueeze_output_0_move", "op__pre_encode_conv_conv_0_Conv_output_0_chip_Pad3", "op__pre_encode_conv_conv_0_Conv_output_0_chip_Slice8", "op__pre_encode_conv_conv_0_Conv_output_0_chip_Slice13", "op__pre_encode_conv_conv_0_Conv_output_0_chip_Slice18", "op__pre_encode_conv_conv_0_Conv_output_0_chip_Concat19", "op__pre_encode_conv_conv_0_Conv_output_0_chip_t22_move", "op__pre_encode_conv_conv_0_Conv_output_0_chip_t22_QuantizeLinear", "op__pre_encode_conv_conv_0_Conv_output_0_chip_Conv24_quant", "op_fold_freq_windows_0", "op__pre_encode_conv_conv_2_Conv_output_0_chip_Conv51_quant", "op_fold_flatten_1", "op__v_7897_chip_Conv59_quant", "op__v_7897_chip_Transpose60", "op__pos_enc_Mul_output_0_ew"};
static const unsigned char step_kinds[] = {10, 10, 10, 10, 10, 10, 10, 6, 1, 0, 1, 0, 1, 10, 8};
static const char *const kind_names[] = {"folded steps", "int8 conv (P4 vector code)", "depthwise conv (float)", "matmul, attention (float)", "softmax", "layer norm", "quantise / dequantise", "sigmoid", "fused add / mul / relu", "add / mul", "moving data (pad, slice, transpose...)"};

const EarModel ear_front = {
    .name = "front", .init = activations_init, .run = run_model, .run_profiled = run_profiled,
    .input = input, .output = output, .input_size = sizeof(tensor_audio_signal) / sizeof(float),
    .output_size = sizeof(tensor__pos_enc_Mul_output_0) / sizeof(float), .steps = 15, .kinds = 11,
    .step_names = step_names, .step_kinds = step_kinds, .kind_names = kind_names,
};
