#pragma once
#include "esp_err.h"
typedef struct { int nothing; } esp_hosted_bt_host_stack_cfg_t;
#define ESP_HOSTED_BT_HOST_STACK_CONFIG_DEFAULT() (esp_hosted_bt_host_stack_cfg_t){0}
static inline esp_err_t esp_hosted_bt_host_stack_setup(esp_hosted_bt_host_stack_cfg_t *how) { (void)how; return ESP_OK; }
