// One work room in PSRAM and one in fast memory, for work that is never done at the same time.
//
// The toy listens to a sentence, thinks, then speaks: the ear's notes are of no use once the words are out, and her
// voice's are of no use once she has spoken. So they lie in the same place. Each tenant gets its pieces once, when the
// toy starts, and may write in them only while it is its turn.
#pragma once
#include <stddef.h>
#include <stdint.h>

typedef enum {
    ROOM_EAR,       // the ear's front and body
    ROOM_VOICE_A,   // her voice's first half: text to the shape of the sound
    ROOM_VOICE_B,   // and the second, which starts when the first is done
    ROOM_SPEECH,    // what she is saying: lies after both halves, which run while it is played
    ROOM_TENANTS
} RoomTenant;

int room_init(void);                              // 0 when the room is there
void *room_take(RoomTenant who, size_t bytes);    // NULL when it does not fit
void *room_take_fast(RoomTenant who, size_t bytes);  // in fast memory; NULL when it does not fit

// Scratch space for the vector maths of her voice, part 0 to ROOM_SCRATCHES - 1: at the end of the fast room.
#define ROOM_SCRATCH_BYTES 4096
#define ROOM_SCRATCHES 6
uint8_t *room_scratch(int part);

// A piece that is never shared: at the end of the room, behind what the tenants need. Ask for it when they all have theirs.
void *room_take_own(size_t bytes);

void room_print(void);
