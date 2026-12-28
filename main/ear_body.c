// The body of Conformer-CTC, int8 layers with float attention, written once for any length.
//
// FEMTO-ML's build of the same model has one fixed length and its own code for each of the 16 layers. Here the
// layers share this code; the length is an argument. Every number comes out the same as in FEMTO's code (checked
// byte for byte at its length) in the int8 layers; the float steps between them (norms, scales, e to the x) are arranged
// for speed, which can change the last digit of a float. The int8 work runs on the P4 vector kernel through ear_int8.c, and every loop is shared between the two cores.
//
// Shapes: float sound frames lie as [step][channel]; int8 layers read and write [channel][step].
#define EAR_WEIGHTS_TABLES
#include "ear_weights.h"
#include <math.h>
#include <stddef.h>
#include "ear_depthwise.h"
#include "ear_exp.h"
#include "ear_folds.h"
#include "ear_int8.h"
#include "ear_memory.h"
#include "esp_timer.h"
#include "fast_matmul.h"
#include "room.h"
#include "two_cores.h"

#define HEAD_WIDTH (EAR_WIDTH / EAR_HEADS)
#define BLOCK 16  // steps worked on together, so that both layouts are read and written in long runs

static int8_t *small, *wide, *scores8, *position8;

// Every layer writes its answers into small and wide, and writing to PSRAM is slow. When the sound is short enough
// they lie in fast memory: wide first, small too if there is room. Without that memory all still works, slower.
static int8_t *fast, *slow_small, *slow_wide;
static size_t fast_bytes;
static float *heads_a, *heads_b, *heads_c, *attention;
static EarBodyTimes spent;

int ear_body_init(void)
{
    const size_t t = EAR_BODY_MAX_STEPS, sheet = t * EAR_WIDTH;
    const size_t widest = EAR_WIDEN > EAR_TOKENS ? EAR_WIDEN : EAR_TOKENS;
#define GET(p, bytes) (p = room_take(ROOM_EAR, (bytes)))
    if (!GET(slow_small, 3 * sheet) || !GET(slow_wide, t * widest) || !GET(position8, EAR_HEADS * (2 * t - 1) * t)
        || !GET(heads_a, sheet * sizeof(float)) || !GET(heads_b, sheet * sizeof(float)) || !GET(heads_c, sheet * sizeof(float))
        || !GET(attention, EAR_HEADS * t * t * sizeof(float)))
        return -1;
#undef GET
    scores8 = slow_wide;
    return 0;
}

const int8_t *ear_body_scores(void) { return scores8; }

EarBodyTimes ear_body_times(int reset)
{
    const EarBodyTimes t = spent;
    if (reset) spent = (EarBodyTimes){0};
    return t;
}

// A scale ready for float -> int8: one division for a whole loop, and the limits before rounding.
typedef struct {
    float per_unit, low, high;
    int zero;
} ToInt8;

static inline ToInt8 ready(EarScale s) { return (ToInt8){1.0f / s.scale, (float)(-128 - s.zero), (float)(127 - s.zero), s.zero}; }

static inline int8_t to_int8(float x, ToInt8 s)
{
    return (int8_t)((int)lroundf(fminf(fmaxf(x * s.per_unit, s.low), s.high)) + s.zero);
}

static inline float to_float(int8_t q, EarScale s) { return s.scale * (float)((int)q - s.zero); }

static void dense(const EarDense *d, int zero_in, const int8_t *x, int8_t *y, int steps)
{
    const int64_t t0 = esp_timer_get_time();
    ear_dense_s8(x, zero_in, d->rows, d->row_bytes, d->offset, d->scale, d->lut, y, d->inputs, d->outputs, steps, d->zero_out);
    spent.dense_us += esp_timer_get_time() - t0;
}

// ---- layer norm, then int8, turned to [channel][step] ----------------------------------------------------------

typedef struct {
    const float *x;
    EarNorm norm;
    EarScale scale;
    int8_t *y;
    int steps;
} NormJob;

_Static_assert(EAR_WIDTH % 4 == 0, "norm_row works on four at a time");

static void norm_row(const float *x, float *y, EarNorm n)
{
    const float share = 1.0f / EAR_WIDTH;
    // Four running sums: the float unit need not wait for one addition before it starts the next.
    float a = 0.0f, b = 0.0f, d = 0.0f, e = 0.0f;
    for (int c = 0; c < EAR_WIDTH; c += 4) {
        a += x[c];
        b += x[c + 1];
        d += x[c + 2];
        e += x[c + 3];
    }
    const float mean = (a + b + d + e) * share;
    a = b = d = e = 0.0f;
    for (int c = 0; c < EAR_WIDTH; c += 4) {
        const float a1 = x[c] - mean, b1 = x[c + 1] - mean, d1 = x[c + 2] - mean, e1 = x[c + 3] - mean;
        a += a1 * a1;
        b += b1 * b1;
        d += d1 * d1;
        e += e1 * e1;
    }
    const float r = 1.0f / sqrtf((a + b + d + e) * share + EAR_NORM_EPS);
    for (int c = 0; c < EAR_WIDTH; ++c) y[c] = (x[c] - mean) * r * n.gain[c] + n.bias[c];
}

static void norm_half(void *arg, int part)
{
    const NormJob *j = (const NormJob *)arg;
    const int mid = j->steps / 2, end = part ? j->steps : mid;
    const ToInt8 scale = ready(j->scale);
    float rows[BLOCK][EAR_WIDTH];
    for (int t = part ? mid : 0; t < end; t += BLOCK) {
        const int n = end - t < BLOCK ? end - t : BLOCK;
        for (int i = 0; i < n; ++i) norm_row(j->x + (size_t)(t + i) * EAR_WIDTH, rows[i], j->norm);
        for (int c = 0; c < EAR_WIDTH; ++c) {
            int8_t *y = j->y + (size_t)c * j->steps + t;
            for (int i = 0; i < n; ++i) y[i] = to_int8(rows[i][c], scale);
        }
    }
}

static void norm_to_int8(const float *x, EarNorm norm, EarScale scale, int8_t *y, int steps)
{
    NormJob j = {x, norm, scale, y, steps};
    two_cores_run(norm_half, &j);
}

// Without the norm: just to int8, turned.
static void turn_half(void *arg, int part)
{
    const NormJob *j = (const NormJob *)arg;
    const int mid = EAR_WIDTH / 2;
    const ToInt8 scale = ready(j->scale);
    for (int c = part ? mid : 0; c < (part ? EAR_WIDTH : mid); ++c) {
        const float *x = j->x + c;
        int8_t *y = j->y + (size_t)c * j->steps;
        for (int t = 0; t < j->steps; ++t, x += EAR_WIDTH) y[t] = to_int8(*x, scale);
    }
}

static void norm_in_place_half(void *arg, int part)
{
    const NormJob *j = (const NormJob *)arg;
    const int mid = j->steps / 2;
    float row[EAR_WIDTH];
    for (int t = part ? mid : 0; t < (part ? j->steps : mid); ++t) {
        float *x = (float *)j->x + (size_t)t * EAR_WIDTH;
        norm_row(x, row, j->norm);
        for (int c = 0; c < EAR_WIDTH; ++c) x[c] = row[c];
    }
}

// ---- x += weight * (an int8 layer's output) ----------------------------------------------------------------------

typedef struct {
    float *x;
    const int8_t *y;
    EarScale scale;
    int halved, steps;
} AddJob;

static void add_half(void *arg, int part)
{
    const AddJob *j = (const AddJob *)arg;
    const int mid = j->steps / 2, end = part ? j->steps : mid;
    for (int t = part ? mid : 0; t < end; t += BLOCK) {
        const int n = end - t < BLOCK ? end - t : BLOCK;
        for (int c = 0; c < EAR_WIDTH; ++c) {
            const int8_t *y = j->y + (size_t)c * j->steps + t;
            float *x = j->x + (size_t)t * EAR_WIDTH + c;
            for (int i = 0; i < n; ++i, x += EAR_WIDTH) {
                const float v = to_float(y[i], j->scale);
                *x += j->halved ? v * 0.5f : v;
            }
        }
    }
}

static void add_back(float *x, const int8_t *y, EarScale scale, int halved, int steps)
{
    AddJob j = {x, y, scale, halved, steps};
    two_cores_run(add_half, &j);
}

// ---- feed forward ------------------------------------------------------------------------------------------------

static void feed_forward(const EarFeedForward *f, float *x, int steps)
{
    norm_to_int8(x, f->norm, f->in, small, steps);
    dense(&f->up, f->in.zero, small, wide, steps);
    dense(&f->down, f->middle_zero, wide, small, steps);
    add_back(x, small, f->out, 1, steps);
}

// ---- attention ---------------------------------------------------------------------------------------------------

typedef struct {
    const EarLayer *layer;
    const int8_t *query, *key, *value;
    float *x;
    int steps;
} HeadsJob;

// Each head's queries [head][step][k] (with their bias), keys [head][k][step] and values [head][step][k] in float,
// and the queries again with the other bias, in int8, for the position tables.
static void heads_half(void *arg, int part)
{
    const HeadsJob *j = (const HeadsJob *)arg;
    const int steps = j->steps, mid = EAR_WIDTH / 2;
    for (int c = part ? mid : 0; c < (part ? EAR_WIDTH : mid); ++c) {
        const int h = c / HEAD_WIDTH, k = c % HEAD_WIDTH;
        const int8_t *q = j->query + (size_t)c * steps, *key = j->key + (size_t)c * steps, *value = j->value + (size_t)c * steps;
        float *qf = heads_a + (size_t)h * steps * HEAD_WIDTH + k, *vf = heads_c + (size_t)h * steps * HEAD_WIDTH + k;
        float *kf = heads_b + (size_t)c * steps;
        int8_t *position = wide + (size_t)c * steps;
        const float query_bias = j->layer->attention.query_bias[c], position_bias = j->layer->attention.position_bias[c];
        const ToInt8 position_in = ready(j->layer->attention.position_in[h]);
        for (int t = 0; t < steps; ++t, qf += HEAD_WIDTH, vf += HEAD_WIDTH) {
            const float v = to_float(q[t], j->layer->attention.query_out);
            *qf = v + query_bias;
            position[t] = to_int8(v + position_bias, position_in);
            kf[t] = to_float(key[t], j->layer->attention.key_out);
            *vf = to_float(value[t], j->layer->attention.value_out);
        }
    }
}

// Adds the position scores, scales, and turns each row into weights that add up to 1.
// The scores of step i lie one table row apart, a long jump each time: BLOCK steps are fetched together.
static void softmax_half(void *arg, int part)
{
    static int8_t near[2][BLOCK][2 * EAR_BODY_MAX_STEPS];  // [core][step of the block][table row]
    const HeadsJob *j = (const HeadsJob *)arg;
    const int steps = j->steps, rows = EAR_HEADS * steps, mid = rows / 2, end = part ? rows : mid;
    const float shrink = 1.0f / EAR_ATTENTION_SCALE;
    for (int r = part ? mid : 0; r < end;) {
        const int h = r / steps, first = r % steps;
        int n = steps - first < BLOCK ? steps - first : BLOCK;
        if (n > end - r) n = end - r;
        const int from = steps - first - n, to = 2 * steps - 1 - first;  // the table rows these steps need
        const int8_t *table = position8 + ((size_t)h * (2 * steps - 1) + from) * steps + first;
        for (int d = from; d < to; ++d, table += steps)
            for (int i = 0; i < n; ++i) near[part][i][d] = table[i];

        const EarScale scale = j->layer->attention.position_out[h];
        for (int i = 0; i < n; ++i, ++r) {
            const int8_t *position = near[part][i] + steps - 1 - first - i;
            float *a = attention + (size_t)r * steps, top = -1e30f, sum = 0.0f;
            for (int t = 0; t < steps; ++t) {
                a[t] = (a[t] + to_float(position[t], scale)) * shrink;
                if (a[t] > top) top = a[t];
            }
            for (int t = 0; t < steps; ++t) {
                const float e = ear_exp(a[t] - top);
                a[t] = e;
                sum += e;
            }
            const float share = 1.0f / sum;
            for (int t = 0; t < steps; ++t) a[t] *= share;
        }
    }
}

static void mixed_half(void *arg, int part)
{
    const HeadsJob *j = (const HeadsJob *)arg;
    const int steps = j->steps, mid = EAR_WIDTH / 2;
    const ToInt8 mixed = ready(j->layer->attention.mixed);
    for (int c = part ? mid : 0; c < (part ? EAR_WIDTH : mid); ++c) {
        const float *x = heads_a + (size_t)(c / HEAD_WIDTH) * steps * HEAD_WIDTH + c % HEAD_WIDTH;
        int8_t *y = small + (size_t)c * steps;
        for (int t = 0; t < steps; ++t, x += HEAD_WIDTH) y[t] = to_int8(*x, mixed);
    }
}

static void self_attention(const EarLayer *l, float *x, int steps)
{
    const size_t sheet = (size_t)steps * EAR_WIDTH;
    norm_to_int8(x, l->attention.norm, l->attention.in, wide, steps);
    HeadsJob j = {l, small, small + sheet, small + 2 * sheet, x, steps};
    dense(&l->attention.query, l->attention.in.zero, wide, small, steps);
    dense(&l->attention.key, l->attention.in.zero, wide, small + sheet, steps);
    dense(&l->attention.value, l->attention.in.zero, wide, small + 2 * sheet, steps);
    two_cores_run(heads_half, &j);

    const int64_t t0 = esp_timer_get_time();
    matmul_f32(heads_a, heads_b, attention, EAR_HEADS, steps, HEAD_WIDTH, steps, 1);
    const int64_t t1 = esp_timer_get_time();
    for (int h = 0; h < EAR_HEADS; ++h) {
        // A shorter sentence uses the middle of the table: how far apart two steps are is all that matters.
        EarDense table = l->attention.position[h];
        const int skip = EAR_BODY_MAX_STEPS - steps;
        table.rows += (size_t)skip * table.row_bytes;
        table.offset += skip;
        table.scale += skip;
        table.outputs = 2 * steps - 1;
        dense(&table, l->attention.position_in[h].zero, wide + (size_t)h * HEAD_WIDTH * steps, position8 + (size_t)h * (2 * steps - 1) * steps, steps);
    }
    const int64_t t2 = esp_timer_get_time();
    two_cores_run(softmax_half, &j);
    const int64_t t3 = esp_timer_get_time();
    matmul_f32(attention, heads_c, heads_a, EAR_HEADS, steps, steps, HEAD_WIDTH, 1);
    spent.attention_us += t1 - t0 + esp_timer_get_time() - t3;
    spent.softmax_us += t3 - t2;

    two_cores_run(mixed_half, &j);
    dense(&l->attention.join, l->attention.mixed.zero, small, wide, steps);
    add_back(x, wide, l->attention.out, 0, steps);
}

// ---- convolution -------------------------------------------------------------------------------------------------

typedef struct {
    EarScale scale;
    int count;
} SwishJob;

static void swish_half(void *arg, int part)
{
    const SwishJob *j = (const SwishJob *)arg;
    const int mid = j->count / 2;
    const ToInt8 scale = ready(j->scale);
    for (int i = part ? mid : 0; i < (part ? j->count : mid); ++i) {
        const float x = heads_b[i], gate = 1.0f / (1.0f + ear_exp(-x));
        small[i] = to_int8(x * gate, scale);
    }
}

static void convolution(const EarLayer *l, float *x, int steps)
{
    norm_to_int8(x, l->conv.norm, l->conv.in, small, steps);
    dense(&l->conv.widen, l->conv.in.zero, small, wide, steps);
    const int64_t t0 = esp_timer_get_time();
    fold_gate(wide, heads_a, steps * EAR_WIDTH, l->conv.gate.scale, l->conv.gate.zero);
    depthwise1d_f32_ncl(heads_a, l->conv.depthwise, l->conv.depthwise_bias, heads_b, EAR_WIDTH, steps, EAR_KERNEL, steps, EAR_KERNEL / 2);
    SwishJob j = {l->conv.active, steps * EAR_WIDTH};
    two_cores_run(swish_half, &j);
    spent.conv_us += esp_timer_get_time() - t0;
    dense(&l->conv.join, l->conv.active.zero, small, wide, steps);
    add_back(x, wide, l->conv.out, 0, steps);
}

// ---- the whole body ----------------------------------------------------------------------------------------------

typedef struct {
    int16_t *best;
    int steps;
} BestJob;

static void best_half(void *arg, int part)
{
    const BestJob *j = (const BestJob *)arg;
    const int mid = j->steps / 2, first = part ? mid : 0, end = part ? j->steps : mid;
    int8_t top[BLOCK];
    for (int t = first; t < end; t += BLOCK) {
        const int n = end - t < BLOCK ? end - t : BLOCK;
        for (int i = 0; i < n; ++i) {
            top[i] = scores8[t + i];
            j->best[t + i] = 0;
        }
        for (int c = 1; c < EAR_TOKENS; ++c) {
            const int8_t *s = scores8 + (size_t)c * j->steps + t;
            for (int i = 0; i < n; ++i) {
                if (s[i] > top[i]) {
                    top[i] = s[i];
                    j->best[t + i] = (int16_t)c;
                }
            }
        }
    }
}

size_t ear_body_use_fast_memory(size_t leave)
{
    const size_t most = heap_caps_get_largest_free_block(EAR_FAST_MEMORY);
    if (fast || most < leave + EAR_WIDEN * 16) return fast_bytes;  // not worth it for so little
    fast = heap_caps_aligned_alloc(16, (most - leave) & ~15u, EAR_FAST_MEMORY);
    fast_bytes = fast ? (most - leave) & ~15u : 0;
    return fast_bytes;
}

static void choose_memory(int steps)
{
    const size_t for_wide = ((size_t)EAR_WIDEN * steps + 15) & ~15u, for_small = (size_t)3 * EAR_WIDTH * steps;
    wide = for_wide <= fast_bytes ? fast : slow_wide;
    small = for_wide + for_small <= fast_bytes ? fast + for_wide : slow_small;
}

int ear_body_run(float *x, int steps, int16_t *best, int (*stop)(void))
{
    choose_memory(steps);
    const int64_t t0 = esp_timer_get_time();
    const EarBodyTimes before = spent;
    for (int n = 0; n < EAR_LAYERS; ++n) {
        if (stop && stop()) return 0;
        const EarLayer *l = &ear_layers[n];
        feed_forward(&l->first, x, steps);
        self_attention(l, x, steps);
        convolution(l, x, steps);
        feed_forward(&l->second, x, steps);
        NormJob j = {.x = x, .norm = l->norm, .steps = steps};
        two_cores_run(norm_in_place_half, &j);
    }

    // The last step: a score for every token, and the best one of each step.
    NormJob turn = {.x = x, .scale = ear_last_in, .y = small, .steps = steps};
    two_cores_run(turn_half, &turn);
    dense(&ear_last, ear_last_in.zero, small, scores8, steps);
    BestJob b = {best, steps};
    two_cores_run(best_half, &b);

    const int64_t named = spent.dense_us + spent.attention_us + spent.softmax_us + spent.conv_us
                          - before.dense_us - before.attention_us - before.softmax_us - before.conv_us;
    spent.other_us += esp_timer_get_time() - t0 - named;
    return 1;
}
