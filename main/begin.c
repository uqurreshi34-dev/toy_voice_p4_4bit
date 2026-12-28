#include "begin.h"
#include <math.h>
#include <stdbool.h>
#include <stdint.h>

// Tested on 484 sentences said after 'Hey Jarvis' in many voices, with gaps of 0 to 2.2 s (tests/near/gap.py).
#define FRAMES_A_SECOND 100
#define LEAST_QUIET 12   // frames: a shorter silence is part of a word, like the one before the p in 'Mr P'
#define LEAD 15          // frames of the silence the ear still gets
#define BACK 40          // frames: the wake word may have ended this long before it was noticed
#define TALK 12          // frames of talk after it: then the sentence is already going on, and it is too late
#define WAKE 100         // frames in which the wake word was said
#define LOUDEST 30       // of those, taken for how loud the voice is
#define OVER_ROOM 1.5f
#define SHARE_LEAST 0.08f  // quiet is under this share of the voice at least...
#define SHARE_MOST 0.2f    // ... and at most, unless the room itself is louder

static float level(const short *sound, int count)
{
    int64_t sum = 0;
    for (int i = 0; i < count; ++i) sum += (int32_t)sound[i] * sound[i];
    return sqrtf((float)sum / count);
}

static float voice_level(const short *sound, int frame, int frames)  // the mean of the loudest
{
    float top[LOUDEST] = {0};  // smallest first
    for (int f = 0; f < frames; ++f) {
        const float l = level(sound + f * frame, frame);
        if (l <= top[0]) continue;
        int i = 0;
        for (; i + 1 < LOUDEST && top[i + 1] < l; ++i) top[i] = top[i + 1];
        top[i] = l;
    }
    float sum = 0;
    for (int i = 0; i < LOUDEST; ++i) sum += top[i];
    return sum / LOUDEST;
}

int begin_after_wake(const short *sound, int samples, int woken, int rate, int room)
{
    const int frame = rate / FRAMES_A_SECOND, frames = samples / frame, noticed = woken / frame;
    if (noticed < WAKE || frames <= noticed) return BEGIN_NONE;
    const float voice = voice_level(sound + (noticed - WAKE) * frame, frame, WAKE), over_room = room * OVER_ROOM;
    float line = fminf(voice * SHARE_MOST, sqrtf(room * voice));
    line = fmaxf(fmaxf(line, over_room), voice * SHARE_LEAST);
    int quiet = 0, talk = 0;
    for (int f = noticed - BACK; f < frames; ++f) {
        if (level(sound + f * frame, frame) < line) {
            ++quiet;
            continue;
        }
        if (quiet >= LEAST_QUIET) return (f - (quiet - 3 < LEAD ? quiet - 3 : LEAD)) * frame;
        quiet = 0;
        if (f >= noticed - 5 && ++talk > TALK) return BEGIN_NONE;
    }
    return BEGIN_NONE;
}
