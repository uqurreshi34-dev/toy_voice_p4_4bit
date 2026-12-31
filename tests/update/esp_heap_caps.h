#pragma once
#include <stdlib.h>
#define MALLOC_CAP_SPIRAM 0
#define heap_caps_calloc(count, size, caps) calloc(count, size)
#define heap_caps_malloc(size, caps) malloc(size)
#define heap_caps_aligned_alloc(align, size, caps) aligned_alloc(align, ((size) + (align) - 1) / (align) * (align))
#define heap_caps_free free
