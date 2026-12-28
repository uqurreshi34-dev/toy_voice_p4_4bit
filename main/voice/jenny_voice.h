// Jenny on the chip: phonemes in, her voice out, the same steps as JARVIS's voices.Jenny on the PC
// (_sentence and _speak_ids): split long text into pieces, ids with blanks, graph_a, frame counts
// (length scale, speed, lead-in), the same random noise (np.random.default_rng seeded from the
// piece's SHA-256), graph_b window by window, a short gap between pieces, then the comb notch.
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

// Called with each run of finished audio (comb-filtered, -1..1), in order, as soon as it is made.
typedef void (*jenny_audio_fn)(const float *samples, int count, void *user);

#define JENNY_MAX_PIECES 16

typedef struct {
    int pieces;
    int64_t graph_a_us, plan_us, graph_b_us, first_audio_us;  // first_audio_us: from the start of the call
    int samples;
    int left_out;            // samples of silence taken off where two pieces meet, less the pauses put there
    // Per piece, for checking against the PC (tools/make_speak_vector.py):
    uint64_t seed[JENNY_MAX_PIECES];
    int tokens[JENNY_MAX_PIECES];
    int frames[JENNY_MAX_PIECES];
    uint64_t frames_fnv[JENNY_MAX_PIECES];  // FNV-1a of the int32 frame counts per token
    uint64_t noise_fnv[JENNY_MAX_PIECES];   // FNV-1a of the float32 noise, as numpy makes it
} jenny_stats_t;

esp_err_t jenny_voice_init(void);

// From another task: jenny_voice_say() returns after the chunk it is on. _go() before the next speech.
void jenny_voice_stop(void);
void jenny_voice_go(void);
bool jenny_voice_stopped(void);

// How many pieces jenny_voice_say() will cut these phonemes into (each piece costs one graph_a pass), and how many
// phonemes each has (lengths: room for JENNY_MAX_PIECES).
int jenny_voice_pieces(const char *phonemes, int *lengths);

// speed: JARVIS_JENNY_SPEED (1.0 = as measured; 1.10 = 10% quicker). stats may be NULL.
esp_err_t jenny_voice_say(const char *phonemes, double speed, jenny_audio_fn on_audio, void *user,
                          jenny_stats_t *stats);
