// Made by tools/make_hearing_models.py. Do not edit.
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define HEARING_SLICE_MS 10
typedef struct {
    const char *name;
    const uint8_t *data;
    float cutoff;  // sure when the average of the last `window` answers is over this
    int window, arena;
    int said_ms;   // from the start of the wake word until it is noticed; 0 for the speech model
} HearingModel;
extern const HearingModel hearing_wake, hearing_speech;
#ifdef __cplusplus
}
#endif
