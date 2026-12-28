// Int8 Conv1D for the ear, around the cousin's vector maths (pie_gemm_mblk16_s8_vsmulas), on both cores.
//
// The maths itself is quick; waiting for memory is not. The filters live in PSRAM, far too many for the cache, so
// they should be fetched as seldom as possible. The input is copied into fast memory in blocks of 16 output frames
// ("tiles"), as many as fit. Then a small block of filters is fetched once and runs over all of those tiles before
// the next block. The cores take blocks from one counter, so neither waits while there is work left.
//
// The sums are whole numbers (exact in any order) and the rounding is his, so the output bytes are the
// same. Layers this does not suit go to his kernel unchanged.
#include "ear_int8.h"
#include <math.h>
#include <stdatomic.h>
#include <string.h>
#include "esp32_p4_conv1d_ncl_simd.h"
#include "esp32_p4_pie_common.h"
#include "two_cores.h"

#define TILE 16                  // output frames his maths works on at once
#define ROWS 16                  // filters per call
#define READ_AHEAD 32            // his loop loads up to two vectors past the end of the input block
#define POOL_BYTES (128 * 1024)  // tiles, in internal memory
#define BLOCK_BYTES (12 * 1024)  // filters fetched together: they and a tile stay in the first cache
#define BLOCKS 11                // at least this many blocks when a layer has enough filters, to share evenly
#define FILTER_BYTES (16 * 1024)  // filters that need padding to a multiple of 16
#define MAX_FILTERS 2048
#define KEPT_LAYERS 4            // layers whose filter constants are worked out once and kept...
#define KEPT_FILTERS 256         // ... if they have at most this many filters

static uint8_t pool[POOL_BYTES] __attribute__((aligned(16)));
static int8_t padded_filters[FILTER_BYTES + READ_AHEAD] __attribute__((aligned(16)));
uint8_t *ear_int8_pool(size_t *size) { *size = sizeof pool; return pool; }

static int32_t sums[2][ROWS * TILE] __attribute__((aligned(16)));
static int32_t filter_const[MAX_FILTERS];  // bias + input offset x sum of the filter
static struct {
    const int8_t *filters;
    const int32_t *bias;
    int32_t in_zp, value[KEPT_FILTERS];
} kept[KEPT_LAYERS];

// Cycles spent on each kind of work, per core. Only speed_check asks for them; elsewhere this is nothing at all.
#ifdef EAR_PROFILE
#include "esp_cpu.h"
uint64_t ear_int8_cycles[2][3];  // [core][copying tiles, vector maths, rounding]
#define LAP_START uint32_t lap = esp_cpu_get_cycle_count()
#define LAP(part, kind) do { const uint32_t now = esp_cpu_get_cycle_count(); ear_int8_cycles[part][kind] += now - lap; lap = now; } while (0)
#else
#define LAP_START (void)0
#define LAP(part, kind) (void)0
#endif

typedef struct {
    const int8_t *in, *filters, *lut;  // filters: one row of k_pad bytes each
    const float *scale;
    const int32_t *offset;             // one per filter: bias + input offset x sum of the filter
    int8_t *out;
    int batch, channels, length, out_ch, kernel, stride, pad_left, dilation;
    int out_len, tiles, k_pad;
    int32_t in_zp, out_zp, min, max;
    int first, count, tile_bytes;  // the tiles in the pool now
    int block;                     // filters in a block
    atomic_int next;               // the next tile to copy, or block of filters to run
} Conv;

static void copy_tile(const Conv *c, int item, uint8_t *to)
{
    const int8_t *in = c->in + (size_t)(item / c->tiles) * c->channels * c->length;
    const int first = item % c->tiles * TILE;
    const int frames = c->out_len - first < TILE ? c->out_len - first : TILE;
    const int8_t outside = (int8_t)-c->in_zp;

    for (int ch = 0; ch < c->channels; ++ch, in += c->length) {
        for (int k = 0; k < c->kernel; ++k, to += TILE) {
            const int start = first * c->stride - c->pad_left + k * c->dilation;
            const bool inside = start >= 0 && start + (frames - 1) * c->stride < c->length;
            if (inside && c->stride == 1) {
                memcpy(to, in + start, frames);
            } else if (inside) {
                for (int t = 0; t < frames; ++t) to[t] = (uint8_t)in[start + t * c->stride];
            } else {
                for (int t = 0; t < frames; ++t) {
                    const int at = start + t * c->stride;
                    to[t] = (uint8_t)(at >= 0 && at < c->length ? in[at] : outside);
                }
            }
            if (frames < TILE) memset(to + frames, 0, TILE - frames);
        }
    }
    memset(to, 0, (size_t)(c->k_pad - c->channels * c->kernel) * TILE);
}

// Sum -> int8, one filter's frames: his rounding (pie_fpu_round_i32), in 32 bits. Eight side by side, so that the
// float unit always has the next one to start on.
static void finish_row(const Conv *c, int filter, const int32_t *sum, int frames, int8_t *out)
{
    const int32_t add = c->offset[filter], zp = c->out_zp;
    const float scale = c->scale[filter], lo = (float)(c->min - zp), hi = (float)(c->max - zp);
    const int8_t *lut = c->lut ? c->lut + 128 : NULL;
    int t = 0;
#define EACH(F) F(0) F(1) F(2) F(3) F(4) F(5) F(6) F(7)
    for (; t + 8 <= frames; t += 8, sum += 8, out += 8) {
#define TO_FLOAT(i) float x##i = (float)(sum[i] + add);
#define SCALED(i) x##i *= scale;
#define ABOVE(i) x##i = fmaxf(x##i, lo);
#define BELOW(i) x##i = fminf(x##i, hi);
#define ROUNDED(i) const int32_t v##i = pie_fpu_round_i32(x##i) + zp;
#define PUT(i) out[i] = (int8_t)v##i;
#define LOOK_UP(i) out[i] = lut[v##i];
        EACH(TO_FLOAT) EACH(SCALED) EACH(ABOVE) EACH(BELOW) EACH(ROUNDED)
        if (lut) {
            EACH(LOOK_UP)
        } else {
            EACH(PUT)
        }
    }
    for (int i = 0; t < frames; ++t, ++i) {
        const int32_t v = pie_fpu_round_i32(fminf(fmaxf((float)(sum[i] + add) * scale, lo), hi)) + zp;
        out[i] = lut ? lut[v] : (int8_t)v;
    }
}

static void run_filters(const Conv *c, int item, const uint8_t *tile, int f0, int f1, int part)
{
    const int first = item % c->tiles * TILE;
    const int frames = c->out_len - first < TILE ? c->out_len - first : TILE;
    int8_t *out = c->out + (size_t)(item / c->tiles) * c->out_ch * c->out_len + first;
    int32_t *sum = sums[part];
    LAP_START;

    for (int f = f0; f < f1; f += ROWS) {
        const int rows = f1 - f < ROWS ? f1 - f : ROWS;
        pie_gemm_mblk16_s8_vsmulas(c->filters + (size_t)f * c->k_pad, (const int8_t *)tile, c->k_pad / 16, rows, sum,
                                   TILE * sizeof(int32_t));
        LAP(part, 1);
        for (int r = 0; r < rows; ++r)
            finish_row(c, f + r, sum + r * TILE, frames, out + (size_t)(f + r) * c->out_len);
        LAP(part, 2);
    }
}

static void copy_tiles(void *arg, int part)
{
    Conv *c = (Conv *)arg;
    (void)part;
    LAP_START;
    for (int i; (i = atomic_fetch_add(&c->next, 1)) < c->count;) copy_tile(c, c->first + i, pool + (size_t)i * c->tile_bytes);
    LAP(part, 0);
}

static void run_blocks(void *arg, int part)
{
    Conv *c = (Conv *)arg;
    pie_ensure_enabled();
    for (int f; (f = atomic_fetch_add(&c->next, 1) * c->block) < c->out_ch;) {
        const int end = f + c->block < c->out_ch ? f + c->block : c->out_ch;
        for (int i = 0; i < c->count; ++i) run_filters(c, c->first + i, pool + (size_t)i * c->tile_bytes, f, end, part);
    }
}

// False if a sum could be too large.
static bool fill_constants(const Conv *c, const int32_t *bias, int taps, int32_t *value)
{
    // Whole sums must fit in 32 bits: |sum| <= 128 x 255 x taps, plus the bias.
    const int64_t room = INT32_MAX - (int64_t)128 * 255 * taps;
    pie_ensure_enabled();
    for (int f = 0; f < c->out_ch; ++f) {
        const int64_t b = bias ? bias[f] : 0;
        if (b > room || b < -room) return false;
        const int32_t sum = c->in_zp ? pie_sum_s8_aligned16(c->filters + (size_t)f * c->k_pad, c->k_pad / 16) : 0;
        value[f] = (int32_t)(b + (int64_t)c->in_zp * sum);
    }
    return true;
}

// Points c->filters at rows of k_pad bytes, and works out each filter's constant. False if it can't.
static bool prepare_filters(Conv *c, const int8_t *filters, const int32_t *bias)
{
    const int taps = c->channels * c->kernel;
    if (taps == c->k_pad && ((uintptr_t)filters & 15) == 0) {
        c->filters = filters;
    } else if ((size_t)c->out_ch * c->k_pad <= FILTER_BYTES) {
        for (int f = 0; f < c->out_ch; ++f) {
            memcpy(padded_filters + f * c->k_pad, filters + f * taps, taps);
            memset(padded_filters + f * c->k_pad + taps, 0, c->k_pad - taps);
        }
        c->filters = padded_filters;
    } else {
        return false;
    }

    // The sum of a filter never changes, and reading them all is slow: kept from the first time.
    int k = KEPT_LAYERS;
    if (c->filters == filters && c->out_ch <= KEPT_FILTERS) {
        for (k = 0; k < KEPT_LAYERS && kept[k].filters; ++k) {
            if (kept[k].filters != filters || kept[k].bias != bias || kept[k].in_zp != c->in_zp) continue;
            c->offset = kept[k].value;
            return true;
        }
    }
    int32_t *value = k < KEPT_LAYERS ? kept[k].value : filter_const;
    if (!fill_constants(c, bias, taps, value)) return false;
    c->offset = value;
    if (k < KEPT_LAYERS) {
        kept[k].bias = bias;
        kept[k].in_zp = c->in_zp;
        kept[k].filters = filters;
    }
    return true;
}

static void run_tiles(Conv *c)
{
    const int items = c->batch * c->tiles, evenly = (c->out_ch / BLOCKS + ROWS - 1) / ROWS * ROWS;
    c->tile_bytes = c->k_pad * TILE;  // the read-ahead past a tile runs into the next one, or READ_AHEAD at the end
    c->block = BLOCK_BYTES / c->k_pad;
    if (c->block > evenly) c->block = evenly;
    if (c->block < ROWS / 2) c->block = ROWS / 2;
    const int most = (POOL_BYTES - READ_AHEAD) / c->tile_bytes;
    for (c->first = 0; c->first < items; c->first += c->count) {
        c->count = items - c->first < most ? items - c->first : most;
        atomic_store(&c->next, 0);
        two_cores_run(copy_tiles, c);
        atomic_store(&c->next, 0);
        two_cores_run(run_blocks, c);
    }
}

static bool run(Conv *c, const int8_t *filters, const int32_t *bias, int pad_right)
{
    const int span = c->length + c->pad_left + pad_right - (c->dilation * (c->kernel - 1) + 1);
    if (span < 0 || c->stride <= 0 || c->out_ch > MAX_FILTERS || c->in_zp < -127 || c->in_zp > 128) return false;
    c->out_len = span / c->stride + 1;
    c->tiles = (c->out_len + TILE - 1) / TILE;
    c->k_pad = (c->channels * c->kernel + 15) & ~15;

    if ((size_t)c->k_pad * TILE + READ_AHEAD > POOL_BYTES || !prepare_filters(c, filters, bias)) return false;
    run_tiles(c);
    return true;
}

int ear_conv_s8_fscale(const int8_t *i, const int8_t *f, const int32_t *bi, int8_t *o, int B, int C, int L, int OC,
                       int K, int S, int pL, int pR, int D, bool oiw, int32_t iz, int32_t fz, const float *sc,
                       int32_t oz, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb, int32_t mn,
                       int32_t mx)
{
    Conv c = {.in = i, .scale = sc, .out = o, .batch = B, .channels = C, .length = L, .out_ch = OC, .kernel = K,
              .stride = S, .pad_left = pL, .dilation = D, .in_zp = iz, .out_zp = oz, .min = mn, .max = mx};
    if (oiw && fz == 0 && sc && run(&c, f, bi, pR)) return 0;
    return conv1d_ncl_s8_fscale_simd(i, f, bi, o, B, C, L, OC, K, S, pL, pR, D, oiw, iz, fz, sc, oz, as, ab, bs, bb,
                                     cs, cb, mn, mx);
}

int ear_conv_s8_flut(const int8_t *i, const int8_t *f, const int32_t *bi, int8_t *o, int B, int C, int L, int OC,
                     int K, int S, int pL, int pR, int D, bool oiw, int32_t iz, int32_t fz, const float *sc,
                     const int8_t *lut, int32_t oz, void *as, size_t ab, void *bs, size_t bb, void *cs, size_t cb,
                     int32_t mn, int32_t mx)
{
    Conv c = {.in = i, .lut = lut, .scale = sc, .out = o, .batch = B, .channels = C, .length = L, .out_ch = OC,
              .kernel = K, .stride = S, .pad_left = pL, .dilation = D, .in_zp = iz, .out_zp = oz,
              .min = mn < -128 ? -128 : mn, .max = mx > 127 ? 127 : mx};
    if (oiw && fz == 0 && sc && lut && run(&c, f, bi, pR)) return 0;
    return conv1d_ncl_s8_flut_simd(i, f, bi, o, B, C, L, OC, K, S, pL, pR, D, oiw, iz, fz, sc, lut, oz, as, ab, bs,
                                   bb, cs, cb, mn, mx);
}

void ear_dense_s8(const int8_t *x, int zero_in, const int8_t *rows, int row_bytes, const int32_t *offset, const float *scale,
                  const int8_t *lut, int8_t *y, int inputs, int outputs, int length, int zero_out)
{
    Conv c = {.in = x, .filters = rows, .lut = lut, .scale = scale, .offset = offset, .out = y, .batch = 1, .channels = inputs,
              .length = length, .out_ch = outputs, .kernel = 1, .stride = 1, .dilation = 1, .out_len = length,
              .tiles = (length + TILE - 1) / TILE, .k_pad = row_bytes, .in_zp = -zero_in, .out_zp = zero_out, .min = -128, .max = 127};
    _Static_assert(POOL_BYTES >= 1024 * TILE + READ_AHEAD, "a tile of the widest layer must fit in the pool");
    run_tiles(&c);
}
