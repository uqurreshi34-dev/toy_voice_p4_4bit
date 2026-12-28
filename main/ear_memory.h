// Where things lie in memory, and how they are fetched.
//
// The big tables of the ear lie in PSRAM, one after another. This has the chip fetch the next piece of them by
// itself while the last one is being used. Nothing but the speed changes.
#pragma once
#include <stdbool.h>
#include "esp_heap_caps.h"

// The chip's really fast memory. MALLOC_CAP_INTERNAL alone also gives out the 32 KB kept for sleep, which is many
// times slower than even PSRAM; only the fast kind can also be used by the DMA.
#define EAR_FAST_MEMORY (MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA | MALLOC_CAP_8BIT)

void ear_memory_fetch_ahead(bool on);
