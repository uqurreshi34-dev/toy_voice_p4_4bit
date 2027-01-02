// The fingerprint of a sound (main/fingerprint.c):
// gcc -Itests/host -Itests/update -Imain tests/test_fingerprint.c main/fingerprint.c -lz
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <zlib.h>
#include "fingerprint.h"

uint32_t esp_rom_crc32_le(uint32_t crc, const uint8_t *data, uint32_t size) { return crc32(crc, data, size); }

int main(void)
{
    static int16_t sound[5000];
    for (int i = 700; i < 4000; ++i) sound[i] = rand() % 5 && (i < 2000 || i > 2300) ? rand() % 9000 - 4500 : 0;
    sound[700] = sound[3999] = 7, sound[1234] = -32768;
    Fingerprint whole = {0};
    fingerprint_add(&whole, sound + 700, 3300);
    assert(whole.samples == 3300 && whole.peak == 32768 && whole.crc == crc32(0, (const uint8_t *)(sound + 700), 6600));
    for (int i = 0; i < 1000; ++i) {  // in pieces, with silence around it
        Fingerprint pieces = {0};
        for (int at = 0, n; at < 5000; at += n) {
            n = 1 + rand() % 600;
            if (n > 5000 - at) n = 5000 - at;
            fingerprint_add(&pieces, sound + at, n);
        }
        assert(pieces.crc == whole.crc && pieces.samples == whole.samples);
    }
    for (int i = 0; i < 1000; ++i) {  // one sample that is a little different
        const int at = 700 + rand() % 3300;
        sound[at] ^= 1;
        Fingerprint other = {0};
        fingerprint_add(&other, sound, 5000);
        assert(other.crc != whole.crc);
        sound[at] ^= 1;
    }
    puts("fingerprints OK");
    return 0;
}
