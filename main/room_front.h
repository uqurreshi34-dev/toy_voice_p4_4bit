// Forced into the front's memory code (front/activations.c): its work room is the shared one (room.h), not its own.
#pragma once
#include "esp_heap_caps.h"
#include "room.h"
#define heap_caps_malloc(bytes, kind) room_take(ROOM_EAR, (bytes))
