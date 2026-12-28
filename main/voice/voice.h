// Her voice: text in, speech from the board's own speaker. Not needed for the rest of the toy: without it the answers
// are only shown.
#pragma once
#include <stdbool.h>
#include <stdint.h>

// NULL when she can speak, otherwise why not. Call it once room.h is ready, before anything else takes much memory.
const char *voice_init(void);
bool voice_ready(void);

typedef struct {
    int64_t began_at;   // when her first sound went to the speaker (esp_timer time), 0: never
    int text_ms, voice_ms, sound_ms;  // working out how to say it, saying it, and how long the speech is
    int waits;          // times the speaker had to wait for her
    bool stopped;
} Spoken;

// Says text and returns when the last of it has been heard, or soon after voice_stop. speed: 1 is her own pace, 0.9 a
// tenth slower. False: nothing was said.
bool voice_say(const char *text, double speed, Spoken *how);
void voice_silent(bool silent);  // all the work, but the speaker stays off: for tests that run all night
void voice_stop(void);  // from another task: silent at once
