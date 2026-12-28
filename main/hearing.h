// Two small models that listen all the time: "was the wake word said?" and "is anyone speaking?"
// microWakeWord's models (Kevin Ahrendt, esphome/micro-wake-word-models, Apache 2.0) on TensorFlow Lite Micro,
// fed by TensorFlow's micro audio frontend, as in JARVIS's toy cam. Another wake word is another model file.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define HEARING_RATE 16000

typedef struct {
    bool wake, speech;
    int wake_percent, speech_percent;  // how sure, 0 to 100
} Heard;

// 0 when both models are ready.
int hearing_init(void);

const char *hearing_wake_word(void);
int hearing_wake_ms(void);  // from the start of the wake word until it is noticed, at most

// Any amount of sound, in order. True when there is a new answer in *heard, every hearing_step_ms() of sound:
// feed at most that much at a time.
// want_wake: false rests the wake word model, while nobody needs it.
bool hearing_feed(const int16_t *sound, int samples, bool want_wake, Heard *heard);
int hearing_step_ms(void);

#ifdef __cplusplus
}
#endif
