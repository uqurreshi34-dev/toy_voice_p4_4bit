#pragma once
#include "esp_err.h"
#include "esp_log.h"
#define ESP_RETURN_ON_ERROR(what, tag, ...) do { const esp_err_t e_ = (what); (void)(tag); if (e_ != ESP_OK) return e_; } while (0)
#define ESP_RETURN_ON_FALSE(good, err, tag, ...) do { (void)(tag); if (!(good)) return err; } while (0)
