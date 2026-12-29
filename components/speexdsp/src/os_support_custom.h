// The echo canceller's memory lies in PSRAM: the fast memory is the ear's.
#pragma once
#include "esp_heap_caps.h"
#define OVERRIDE_SPEEX_ALLOC
static inline void *speex_alloc(int size) { return heap_caps_calloc(1, size, MALLOC_CAP_SPIRAM); }
#define OVERRIDE_SPEEX_FREE
static inline void speex_free(void *ptr) { heap_caps_free(ptr); }
