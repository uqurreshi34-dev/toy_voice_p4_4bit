#include "room.h"
#include <stdint.h>
#include <stdio.h>
#include "ear_int8.h"
#include "esp_heap_caps.h"

#define ROOM_BYTES (6560 * 1024)  // what the ear needs, rounded up; her voice needs less
#define ALIGN 16

static uint8_t *room;
static size_t taken[ROOM_TENANTS], taken_fast[ROOM_TENANTS], own;  // own: at the end, shared with nobody

int room_init(void)
{
    if (!room) room = heap_caps_aligned_alloc(ALIGN, ROOM_BYTES, MALLOC_CAP_SPIRAM);
    return room ? 0 : -1;
}

static size_t most(const size_t *of) { return of[ROOM_VOICE_A] > of[ROOM_VOICE_B] ? of[ROOM_VOICE_A] : of[ROOM_VOICE_B]; }

static void *take(uint8_t *from, size_t size, size_t *used, size_t start, size_t bytes)
{
    bytes = (bytes + ALIGN - 1) & ~(size_t)(ALIGN - 1);
    if (!from || start + *used > size || bytes > size - start - *used) return NULL;
    uint8_t *piece = from + start + *used;
    *used += bytes;
    return piece;
}

void *room_take(RoomTenant who, size_t bytes)
{
    // The speech lies behind both halves: they must have all their pieces before it takes its first.
    if ((who == ROOM_VOICE_A || who == ROOM_VOICE_B) && taken[ROOM_SPEECH]) return NULL;
    return take(room, ROOM_BYTES - own, &taken[who], who == ROOM_SPEECH ? most(taken) : 0, bytes);
}

void *room_take_own(size_t bytes)
{
    bytes = (bytes + ALIGN - 1) & ~(size_t)(ALIGN - 1);
    const size_t speech = most(taken) + taken[ROOM_SPEECH], used = taken[ROOM_EAR] > speech ? taken[ROOM_EAR] : speech;
    if (!room || used + own + bytes > ROOM_BYTES) return NULL;
    own += bytes;
    return room + ROOM_BYTES - own;
}

void *room_take_fast(RoomTenant who, size_t bytes)
{
    size_t size = 0;
    uint8_t *pool = ear_int8_pool(&size);
    size -= ROOM_SCRATCHES * ROOM_SCRATCH_BYTES;
    if (who == ROOM_EAR) return NULL;  // the ear hands out its pool itself
    if ((who == ROOM_VOICE_A || who == ROOM_VOICE_B) && taken_fast[ROOM_SPEECH]) return NULL;
    return take(pool, size, &taken_fast[who], who == ROOM_SPEECH ? most(taken_fast) : 0, bytes);
}

uint8_t *room_scratch(int part)
{
    size_t size = 0;
    uint8_t *pool = ear_int8_pool(&size);
    return pool + size - (ROOM_SCRATCHES - part) * ROOM_SCRATCH_BYTES;
}

void room_print(void)
{
    printf("work room %u KB: ear %u, voice %u and %u, speech %u, shared with nobody %u; fast: voice %u and %u, speech %u\n", (unsigned)(ROOM_BYTES / 1024),
           (unsigned)(taken[ROOM_EAR] / 1024), (unsigned)(taken[ROOM_VOICE_A] / 1024), (unsigned)(taken[ROOM_VOICE_B] / 1024),
           (unsigned)(taken[ROOM_SPEECH] / 1024), (unsigned)(own / 1024), (unsigned)(taken_fast[ROOM_VOICE_A] / 1024),
           (unsigned)(taken_fast[ROOM_VOICE_B] / 1024), (unsigned)(taken_fast[ROOM_SPEECH] / 1024));
}
