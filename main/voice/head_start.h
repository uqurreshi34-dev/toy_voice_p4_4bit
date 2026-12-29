// A long answer is made in pieces, and each new piece takes a while before its first sound. When the pieces before it are
// too short to cover that, the speaker has to begin a little later, so that it never waits in the middle.
#pragma once

typedef struct {
    int piece_ms, chunk_ms;           // how long she takes: before a piece's first chunk, and for each chunk
    int chunk_sound_ms, gap_ms;       // sound in a whole chunk, and the pause between two pieces
    int left_out_ms;                  // silence taken off the very beginning: sound that is not there to cover anything
    int spare_ms;
    int made;                         // chunks of the first piece that were made before: there at once
} head_start_t;

// ms to hold back from the moment her first chunk is ready. first_sound_ms: how much sound the first piece makes (known);
// letters: how long the text of each piece is (the later pieces are guessed from it).
int head_start_ms(const head_start_t *how, int first_sound_ms, const int *letters, int pieces);

// Later, while she speaks: how much sound must be in hand now, so that the speaker never waits in what is still to come.
// piece: the one she is at, its sound as far as known; chunks: how many of it are done. 0: nothing is left to do.
int still_needed_ms(const head_start_t *how, int first_sound_ms, const int *letters, int pieces, int piece, int piece_sound_ms, int chunks);
