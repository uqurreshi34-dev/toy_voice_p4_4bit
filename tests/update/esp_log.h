#pragma once
#include <stdio.h>
#define ESP_LOG_DEBUG 4
#define ESP_LOGE(tag, ...) (void)(tag)
#define ESP_LOGW(tag, ...) (void)(tag)
#define ESP_LOGI(tag, ...) (void)(tag)
#define ESP_LOGD(tag, ...) (void)(tag)
#define ESP_LOGV(tag, ...) (void)(tag)
#define ESP_LOG_BUFFER_HEX_LEVEL(tag, data, size, level) (void)(tag), (void)(data), (void)(size)
