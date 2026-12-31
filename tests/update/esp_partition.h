#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"
typedef struct { const char *label; uint32_t address, size; } esp_partition_t;
enum { ESP_PARTITION_TYPE_DATA, ESP_PARTITION_TYPE_APP }; enum { ESP_PARTITION_SUBTYPE_ANY };
const esp_partition_t *esp_partition_find_first(int, int, const char *);
esp_err_t esp_partition_read(const esp_partition_t *, size_t, void *, size_t);
esp_err_t esp_partition_write(const esp_partition_t *, size_t, const void *, size_t);
esp_err_t esp_partition_erase_range(const esp_partition_t *, size_t, size_t);
