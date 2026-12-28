#include "near.h"
#include <math.h>
#include <stdlib.h>

void near_start(Near *n, int block_ms) { *n = (Near){.block_ms = block_ms}; }

void near_feed(Near *n, int loudness, bool listening)
{
    n->raw[n->count % NEAR_SMOOTH] = loudness;
    int sum = 0;
    for (int i = 0; i < NEAR_SMOOTH; ++i) sum += n->raw[i];
    const int level = sum / NEAR_SMOOTH;
    n->level[n->count % NEAR_BLOCKS] = level;
    n->said[n->count % NEAR_BLOCKS] = listening;
    // Only the place in the two rings matters: kept small, for a toy that is on for weeks.
    if (++n->count == 2 * NEAR_BLOCKS) n->count = NEAR_BLOCKS;
    if (listening && level > n->voice && (n->voice || level > n->room * NEAR_OVER_ROOM)) n->voice = level;
}

static int blocks_of(const Near *n, int ms)
{
    int blocks = ms / n->block_ms;
    if (blocks > n->count) blocks = n->count;
    return blocks > NEAR_BLOCKS ? NEAR_BLOCKS : blocks;
}

int near_loudest(const Near *n, int ms)
{
    int loudest = 0;
    for (int i = blocks_of(n, ms); i > 0; --i) {
        const int level = n->level[(n->count - i) % NEAR_BLOCKS];
        if (level > loudest) loudest = level;
    }
    return loudest;
}

static int by_size(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }

// How loud the room is when nobody talks to the toy: as loud as its louder moments, but not its loudest. A short
// shout, or the child talking to someone else, is not the room. Nothing but talk lately: it is as it was.
static void hear_room(Near *n)
{
    static int levels[NEAR_BLOCKS];
    int count = 0;
    for (int i = blocks_of(n, NEAR_ROOM_MS); i > 0; --i) {
        const int at = (n->count - i) % NEAR_BLOCKS;
        if (!n->said[at]) levels[count++] = n->level[at];
    }
    if (!count) return;
    qsort(levels, count, sizeof *levels, by_size);
    n->room = levels[(count - 1) * NEAR_ROOM_SHARE / 100];
}

void near_begin(Near *n, int ms)
{
    n->voice = near_loudest(n, ms);
    n->unsure_ms = 0;
    for (int i = blocks_of(n, ms); i > 0; --i) n->said[(n->count - i) % NEAR_BLOCKS] = true;
    hear_room(n);
}

void near_wait(Near *n)
{
    n->voice = 0;
    n->unsure_ms = 0;
    hear_room(n);
}

bool near_speech(Near *n, bool speech)
{
    if (!speech || !n->voice) return false;
    const int level = near_loudest(n, NEAR_HOLD_MS);
    // Halfway between the room and the voice, as ears count: the same number of times over one as under the other.
    float line = sqrtf((float)n->room * n->voice);
    const float least = n->voice * NEAR_LEAST / 100.0f, most = n->voice * NEAR_MOST / 100.0f;
    if (line > most) line = most;
    if (line < least) line = least;
    if (level < line) return false;
    // In a loud room the TV is over the line too. A soft end of the sentence may be hidden in it, so it is waited for,
    // but not for as long as the TV is on.
    const bool sure = level >= n->room * NEAR_OVER_ROOM;
    n->unsure_ms = sure ? 0 : n->unsure_ms + n->block_ms;
    return n->unsure_ms <= NEAR_UNSURE_MS;
}
