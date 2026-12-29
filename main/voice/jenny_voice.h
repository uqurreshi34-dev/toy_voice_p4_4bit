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
    int graph_a_runs, graph_b_runs;  // how often each half worked
    int64_t own_piece_us, own_chunk_us;  // the same work, but only where nothing else disturbed her (jenny_voice_disturbed)
    int own_piece_runs, own_chunk_runs;
    int at_piece, at_chunk;              // while she works: where in the text the sound is that is handed over now
    int made;                // chunks of the first piece that jenny_voice_prepare had made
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
void jenny_voice_disturbed(void);  // from another task: it is working on her cores right now

// Makes the beginning of what she will probably say soon, while nobody waits for it: jenny_voice_say() then starts with it
// at once and works out the rest while it sounds. place: 0 to JENNY_PLACES - 1; what lay there goes. stop: asked after
// each step (0.6 s at most); true: give up, somebody speaks. True when it lies there. Not while she speaks or the ear works.
#define JENNY_PLACES 6
bool jenny_voice_prepare(int place, const char *phonemes, double speed, bool (*stop)(void));

// How many pieces jenny_voice_say() will cut these phonemes into (each piece costs one graph_a pass), and how many
// phonemes each has (lengths: room for JENNY_MAX_PIECES).
int jenny_voice_pieces(const char *phonemes, int *lengths);

// speed: JARVIS_JENNY_SPEED (1.0 = as measured; 1.10 = 10% quicker). stats may be NULL.
esp_err_t jenny_voice_say(const char *phonemes, double speed, jenny_audio_fn on_audio, void *user,
                          jenny_stats_t *stats);
