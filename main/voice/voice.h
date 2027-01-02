// Her voice: text in, speech from the board's own speaker. Not needed for the rest of the toy: without it the answers
// are only shown.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "fingerprint.h"

// NULL when she can speak, otherwise why not. Call it once room.h is ready, before anything else takes much memory.
const char *voice_init(void);
bool voice_ready(void);

typedef struct {
    int64_t began_at;   // when her first sound went to the speaker (esp_timer time), 0: never
    int text_ms, voice_ms, sound_ms;  // working out how to say it, saying it, and how long the speech is
    int waits;          // times the speaker had to wait for her
    bool stopped;
    Fingerprint made, kept;  // her sound as she made it, and as it was in the memory when all of it had been played
} Spoken;

// Says text and returns when the last of it has been heard, or soon after voice_stop. speed: 1 is her own pace, 0.9 a
// tenth slower. False: nothing was said.
bool voice_say(const char *text, double speed, Spoken *how);
// Gets the beginning of text ready, for when it is wanted: voice_say then starts about a second sooner. Takes up to 2 s, and
// gives up when stop says so (asked every 0.6 s at most). place: 0 to VOICE_PLACES - 1, each holds one. True: it is ready, now
// or already before. Only while nobody speaks and the ear is not at work: they share their room.
#define VOICE_PLACES 6
bool voice_prepare(int place, const char *text, double speed, bool (*stop)(void));
void voice_wake_speaker(bool on);  // on: she is about to speak, so the speaker may wake up already; off: she will not after all
void voice_silent(bool silent);  // all the work, but the speaker stays off: for tests that run all night
// For work of others while she speaks. It slows her down, so it has to wait until voice_has_time, and says voice_disturbed.
bool voice_begun(void);     // the first of it is on its way to the speaker
// Can she spare this much time, without a pause in what is still to come? Also true when she has nothing left to make.
bool voice_has_time(int us);
void voice_disturbed(int us);  // so much of it was taken; 0: about to
void voice_stop(void);  // from another task: silent at once
