// The fingerprint of a piece of sound: the same sound has the same one, however it comes in pieces. Silence before and after
// it does not count, so what was made can be put beside what the speaker played.
#pragma once
#include <stdint.h>

typedef struct {
    uint32_t crc;
    int samples, silent;  // up to the last one that is not silence, and the silence since
    int peak;
} Fingerprint;            // all 0: nothing yet

void fingerprint_add(Fingerprint *print, const int16_t *sound, int count);
