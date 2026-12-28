// Is it still the child who speaks, or only something further away, such as the TV? Told by loudness: whoever talks
// to the toy is louder than the room. Nothing is measured against a fixed loudness: the line lies between how loud
// this sentence's voice is and how loud the room was before it, so it works for quiet and loud children, in quiet and
// loud rooms, at any microphone setting. No hardware in here.
#pragma once
#include <stdbool.h>

// Tested on recorded children (tests/near): questions quieter than the wake word, with and without talk just before
// the wake word or the button, in quiet and with the TV on. What must never happen is that a child is not heard: when
// a loud TV leaves it in doubt, the toy listens longer.
#define NEAR_HOLD_MS 500    // speech has soft parts and short gaps: this long without anything loud is not one of them
#define NEAR_LEAST 10       // the line is never under this many percent of the voice (the room was quieter than it is)
#define NEAR_MOST 20        // nor over this many: a child has soft words too
#define NEAR_ROOM_MS 10000  // how far back the room is remembered
#define NEAR_WAKE_MS 1200   // the wake word is not part of the room
#define NEAR_ROOM_SHARE 65  // percent of the time the room is quieter than what is called its loudness
#define NEAR_OVER_ROOM 1.5f // this many times louder than that: surely someone close by, and after the button, a voice
#define NEAR_UNSURE_MS 1200 // over the line but maybe only the TV: it keeps a sentence open for this long
#define NEAR_SMOOTH 4       // blocks: a bump or a click is shorter than this, and does not count as a loud voice
#define NEAR_BLOCKS 512     // remembered

typedef struct {
    int raw[NEAR_SMOOTH], level[NEAR_BLOCKS];  // the last blocks' loudness, and the same smoothed
    bool said[NEAR_BLOCKS];                    // part of a sentence, so it says nothing about the room
    int count, block_ms;
    int unsure_ms;    // since it was last surely this voice
    int voice, room;  // how loud this sentence is, and what was there before it
} Near;

void near_start(Near *n, int block_ms);                   // once
void near_feed(Near *n, int loudness, bool listening);    // every block; listening: a sentence is being said
int near_loudest(const Near *n, int ms);                  // of the last ms
void near_begin(Near *n, int ms);                         // a sentence began: the last ms are its voice
void near_wait(Near *n);                                  // a sentence is about to begin: its voice is not known yet
bool near_speech(Near *n, bool speech);                   // every block: speech was heard; is it this sentence's voice?
