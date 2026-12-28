// The ear's body: 16 Conformer layers and the last step, for speech of any length up to EAR_BODY_MAX_STEPS.
#pragma once
#include <stddef.h>
#include <stdint.h>

// One int8 layer, one output frame at a time (kernel 1). rows: one filter each, row_bytes apart (a multiple of 16,
// zeros at the end). offset: bias - zero_in * (sum of the filter), worked out in advance.
typedef struct {
    const int8_t *rows;
    const int32_t *offset;
    const float *scale;  // int32 sum -> int8, per filter
    const int8_t *lut;   // applied to the int8 result (index + 128), or NULL
    int inputs, outputs, row_bytes;
    int zero_out;
} EarDense;

// Float <-> int8: float = scale * (int8 - zero).
typedef struct {
    float scale;
    int zero;
} EarScale;

typedef struct {
    const float *gain, *bias;
} EarNorm;

typedef struct {
    EarNorm norm;
    EarScale in, out;
    EarDense up, down;
    int middle_zero;  // the int8 zero between up (which ends in a swish) and down
} EarFeedForward;

typedef struct {
    EarFeedForward first, second;
    struct {
        EarNorm norm;
        EarScale in, query_out, key_out, value_out, mixed, out;
        const float *query_bias, *position_bias;
        EarScale position_in[EAR_HEADS], position_out[EAR_HEADS];
        EarDense query, key, value, position[EAR_HEADS], join;  // position: 2 * EAR_BODY_MAX_STEPS - 1 filters
    } attention;
    struct {
        EarNorm norm;
        EarScale in, gate, active, out;
        EarDense widen, join;
        const float *depthwise, *depthwise_bias;
    } conv;
    EarNorm norm;
} EarLayer;

// Sets the working memory aside. 0 when it could.
int ear_body_init(void);

// Once everything else has its memory: takes what is left of the fast kind, but for `leave` bytes, to work quicker.
// Returns how much that is.
size_t ear_body_use_fast_memory(size_t leave);

// x: [steps][EAR_WIDTH], changed on the way. best: the winning token of each step. steps: 1 .. EAR_BODY_MAX_STEPS.
// stop (may be NULL) is asked before every layer: when it says yes, the work ends there. 1 when it was finished.
int ear_body_run(float *x, int steps, int16_t *best, int (*stop)(void));

// The last run's scores, [EAR_TOKENS][steps] int8 (for tests).
const int8_t *ear_body_scores(void);

// Microseconds spent in each kind of work since the last call with reset set.
typedef struct {
    int64_t dense_us, attention_us, softmax_us, conv_us, other_us;
} EarBodyTimes;
EarBodyTimes ear_body_times(int reset);
