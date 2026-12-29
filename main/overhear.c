#include "overhear.h"
#include <math.h>
#include <stdatomic.h>
#include <stddef.h>
#include <string.h>
#include "echo.h"
#include "room.h"
#include "sound.h"

#define WAIT_MS 6000     // the most sound that waits. At the start of a story she has no time to spare for about 3 s
#define MOST_BLOCKS 256

static int16_t *row;     // for each block the microphone's sound, then the speaker's
static bool of_her[MOST_BLOCKS];
static int size, blocks, first, lost;  // size: samples in a block
static atomic_int waiting;

// Somebody else: when her own voice is taken out, little is left of it. More of the sound than this stays, and it is louder than
// the room is between her words.
#define STAYS 0.5f
#define OVER_ROOM 2.0f
#define ROOM_RISES 1.003f  // each block: the room may have become louder
#define SMOOTH 0.4f        // the share of the newest block
static float heard, left, room;  // loudness before and after, and the quietest there was

const char *overhear_init(int block, int rate)
{
    blocks = 0;
    size = block;
    const int wanted = WAIT_MS * (rate / 1000) / block;
    if (sound_loopback(true) != ESP_OK || !sound_loopback_works()) {
        sound_loopback(false);
        return "the sound chip does not say what it plays";
    }
    row = wanted > 0 && wanted <= MOST_BLOCKS ? room_take(ROOM_SPEECH, 2 * sizeof *row * block * wanted) : NULL;
    const bool echo = row && echo_start(rate);
    if (!echo || block % echo_step()) {
        echo_stop();
        sound_loopback(false);
        return echo ? "the echo remover works in other steps" : "no memory";
    }
    blocks = wanted;
    return NULL;
}

void overhear_put(const int16_t *microphone, const int16_t *played, bool hers)
{
    if (!blocks) return;
    if (waiting == blocks) {
        first = (first + 1) % blocks;
        --waiting;
        ++lost;
    }
    const int at = (first + waiting++) % blocks;
    memcpy(row + 2 * at * size, microphone, size * sizeof *row);
    memcpy(row + (2 * at + 1) * size, played, size * sizeof *row);
    of_her[at] = hers;
}

static float loudness(const int16_t *sound)
{
    float sum = 0;
    for (int i = 0; i < size; ++i) sum += (float)sound[i] * sound[i];
    return sqrtf(sum / size);
}

static void compare(const int16_t *microphone, const int16_t *cleaned)
{
    heard += (loudness(microphone) - heard) * SMOOTH;
    left += (loudness(cleaned) - left) * SMOOTH;
    room = room <= 0 || left < room ? left : room * ROOM_RISES;
}

bool overhear_somebody(void) { return left > STAYS * heard && left > OVER_ROOM * room; }

bool overhear_take(int16_t *sound, bool *hers)
{
    if (!waiting) return false;
    const int16_t *microphone = row + 2 * first * size;
    *hers = of_her[first];
    if (*hers) echo_clean(microphone, microphone + size, sound, size);
    else memcpy(sound, microphone, size * sizeof *sound);
    compare(microphone, sound);
    first = (first + 1) % blocks;
    --waiting;
    return true;
}

int overhear_waiting(void) { return waiting; }
void overhear_forget(void) { waiting = 0; }

int overhear_lost(void)
{
    const int n = lost;
    lost = 0;
    return n;
}
