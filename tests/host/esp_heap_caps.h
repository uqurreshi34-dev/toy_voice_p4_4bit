#pragma once
#include <stdlib.h>
#define MALLOC_CAP_INTERNAL 0
#define MALLOC_CAP_8BIT 0
#define MALLOC_CAP_SPIRAM 0
#define MALLOC_CAP_DMA 0
#define heap_caps_malloc(s, c) calloc(1, (s))
#define heap_caps_free free
#define heap_caps_get_free_size(c) 0
#define heap_caps_get_largest_free_block(c) ((size_t)0)
#define heap_caps_aligned_alloc(a, s, c) aligned_alloc((a), ((s) + (a) - 1) / (a) * (a))
