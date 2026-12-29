#include "head_start.h"
#include <stdbool.h>

int head_start_ms(const head_start_t *how, int first_sound_ms, const int *letters, int pieces)
{
    if ((pieces < 2 && !how->made) || letters[0] <= 0 || how->chunk_sound_ms <= 0) return 0;
    int ready = 0, sound = -how->left_out_ms, hold = 0;       // when a chunk is ready, and the sound there is before it
    for (int i = 0; i < pieces; ++i) {
        if (i) ready += how->piece_ms, sound += how->gap_ms;
        int left = (int)((long long)first_sound_ms * letters[i] / letters[0]);
        for (int chunk = 0; left > 0; ++chunk, left -= how->chunk_sound_ms) {
            const bool there = i == 0 && chunk < how->made;
            if ((i || chunk) && !there) ready += how->chunk_ms;
            if (i == 0 && how->made && chunk == how->made) ready += how->piece_ms;  // the rest of that piece needs its first half again
            if ((i || chunk) && ready - sound > hold) hold = ready - sound;
            sound += left < how->chunk_sound_ms ? left : how->chunk_sound_ms;
        }
    }
    return hold ? hold + how->spare_ms : 0;
}

int still_needed_ms(const head_start_t *how, int first_sound_ms, const int *letters, int pieces, int piece, int piece_sound_ms, int chunks)
{
    if (letters[0] <= 0 || how->chunk_sound_ms <= 0) return 0;
    int ready = 0, sound = 0, need = 0;
    for (int i = piece; i < pieces; ++i) {
        const bool here = i == piece;
        if (!here) ready += how->piece_ms, sound += how->gap_ms;
        else if (i == 0 && how->made && chunks == how->made) ready += how->piece_ms;
        int left = here ? piece_sound_ms - chunks * how->chunk_sound_ms : (int)((long long)first_sound_ms * letters[i] / letters[0]);
        for (; left > 0; left -= how->chunk_sound_ms) {
            ready += how->chunk_ms;
            if (ready - sound > need) need = ready - sound;
            sound += left < how->chunk_sound_ms ? left : how->chunk_sound_ms;
        }
    }
    return need;
}
