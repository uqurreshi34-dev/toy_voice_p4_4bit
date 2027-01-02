// Plays Jenny while she is still being made: the voice code pushes each run of audio as soon as it
// is ready, and a small task feeds the speaker from behind, so she starts talking after her first
// piece instead of after the whole sentence.
#pragma once

#include <stdint.h>
#include "esp_err.h"
#include "fingerprint.h"

typedef struct {
    int64_t first_sound_us;  // from jenny_player_start() to the first sample handed to the speaker
    int underruns;           // times the speaker caught up with the voice and had to wait
    int64_t waited_us;       // total time it waited
    int samples;
    Fingerprint made;        // of what was pushed
} jenny_player_stats_t;

// Once, after the voice itself: takes the room for what she says.
esp_err_t jenny_player_init(void);

// From another task: not a sound more of this speech.
void jenny_player_stop(void);

// How much of what she says is made but not yet played, in ms. INT_MAX: all of it is made, or she is silent.
// -1: she has not begun yet.
int jenny_player_lead_ms(void);

// The sound chip must already be started (sound_init).
// jenny_player_head_start may change it later, as long as nothing has been pushed yet.
void jenny_player_head_start(int64_t us);
// head_start_us: once her first audio is ready, wait this long before playing it, so the speaker
// starts with that much more in hand (0: play at once). Long sentences need it: each new piece of
// text costs a graph_a pass before its first audio, and the head start covers that gap.
esp_err_t jenny_player_start(int64_t head_start_us);

// Audio in -1..1, in order. Never blocks on the speaker.
void jenny_player_push(const float *samples, int count);

// No more audio: waits until all of it has been played, then stops the task.
void jenny_player_finish(jenny_player_stats_t *stats);

// The sentence as played (int16), valid until the next jenny_player_start().
const int16_t *jenny_player_pcm(int *count);
