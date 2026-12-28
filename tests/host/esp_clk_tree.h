#pragma once
#include <stdint.h>
#define SOC_MOD_CLK_CPU 0
#define ESP_CLK_TREE_SRC_FREQ_PRECISION_EXACT 0
static inline void esp_clk_tree_src_get_freq_hz(int a, int b, uint32_t *hz) { *hz = 400000000; }
