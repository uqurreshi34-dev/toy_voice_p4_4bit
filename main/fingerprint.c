#include "fingerprint.h"
#include <stdlib.h>
#include "esp_rom_crc.h"

void fingerprint_add(Fingerprint *print, const int16_t *sound, int count)
{
    static const int16_t silence[64];
    for (int i = 0; i < count; ++i) {
        if (!sound[i]) {
            if (print->samples) ++print->silent;
            continue;
        }
        int run = 1;
        while (i + run < count && sound[i + run]) ++run;
        for (int left = print->silent; left > 0; left -= 64)
            print->crc = esp_rom_crc32_le(print->crc, (const uint8_t *)silence, (left < 64 ? left : 64) * sizeof *silence);
        print->crc = esp_rom_crc32_le(print->crc, (const uint8_t *)(sound + i), run * sizeof *sound);
        print->samples += print->silent + run;
        print->silent = 0;
        for (int k = i; k < i + run; ++k) if (abs(sound[k]) > print->peak) print->peak = abs(sound[k]);
        i += run - 1;
    }
}
