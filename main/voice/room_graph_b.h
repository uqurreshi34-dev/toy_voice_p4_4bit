// Forced into graph_b's memory code (activations.c): its work room is the shared one (room.h), not its own.
#pragma once
#include "esp_heap_caps.h"
#include "room.h"
#define heap_caps_malloc(bytes, kind) ((kind) & MALLOC_CAP_INTERNAL ? room_take_fast(ROOM_VOICE_B, (bytes)) : room_take(ROOM_VOICE_B, (bytes)))
