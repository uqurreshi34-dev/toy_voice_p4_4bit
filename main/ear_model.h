// One femtoml.com build of part of the ear, as the bench uses it (made by tools/make_model_api.py).
#pragma once
#include <stddef.h>
#include <stdint.h>

#define EAR_MAX_STEPS 2048
#define EAR_MAX_KINDS 16

typedef struct {
    const char *name;
    int (*init)(void);  // 0 when its memory was allocated
    void (*run)(void);
    void (*run_profiled)(uint32_t *cycles);  // CPU cycles of each step
    float *(*input)(void);
    const float *(*output)(void);
    size_t input_size, output_size;  // in floats
    int steps, kinds;
    const char *const *step_names;
    const unsigned char *step_kinds;
    const char *const *kind_names;
} EarModel;

extern const EarModel ear_front;
