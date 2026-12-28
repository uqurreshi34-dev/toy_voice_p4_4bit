// The board's microphone and speaker, through its one ES8311 sound chip: 16-bit mono at 16 kHz, both at the same time.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

#define SOUND_RATE 16000
#define SOUND_OUT_MS 160  // sound handed over is heard up to this much later

esp_err_t sound_init(void);
esp_err_t sound_hear(int16_t *sound, size_t count);        // waits until count samples are there
esp_err_t sound_say(const int16_t *sound, size_t count);   // waits until there is room for them
void sound_amplifier(bool on);                             // off while she is silent: no hiss for the microphone
int64_t sound_amplifier_wakes_us(void);                    // how much longer it swallows what is played: 0 when it is awake, or off
