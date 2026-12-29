// Jenny on the chip (jenny_voice.h). Each step follows JARVIS's voices.Jenny and jenny_text on the
// PC line for line; the comments name the Python each block copies.
#include "jenny_voice.h"

#include <limits.h>
#include <math.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include "comb_notch.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "jenny_graphs.h"
#include "jenny_rng.h"
#include "jenny_settings.h"
#include "mbedtls/sha256.h"
#include "room.h"

static const char *TAG = "jenny";

#define FNV_OFFSET 0xcbf29ce484222325ULL
#define FNV_PRIME 0x100000001b3ULL

static atomic_uint s_disturbed;  // how often something else worked on her cores
static atomic_bool s_stop;  // checked before each chunk (0.6 s of work)
static bool s_ready;
static int s_max_tokens, s_channels, s_window, s_samples, s_hop;

static uint64_t fnv1a(uint64_t hash, const void *data, size_t size)
{
    const uint8_t *bytes = data;
    for (size_t i = 0; i < size; ++i) hash = (hash ^ bytes[i]) * FNV_PRIME;
    return hash;
}

// Between her two halves: the shape of a piece's sound. In the shared room (room.h), so it costs no memory of its own.
#define MOST_FRAMES 640          // 10 s of sound in one piece, twice what her longest takes; a longer one gets its own memory
static float *s_mean, *s_spread, *s_shape, *s_view;

static void *psram(size_t size) { return heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); }

// ---- text: UTF-8 <-> code points, strip, split (jenny_text.split) ----------------------------------

static int utf8_decode(const char *text, uint32_t *out, int max)
{
    const uint8_t *s = (const uint8_t *)text;
    int n = 0;
    while (*s && n < max) {
        uint32_t c = *s++;
        int extra = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
        c &= extra == 3 ? 0x07 : extra == 2 ? 0x0F : extra == 1 ? 0x1F : 0x7F;
        while (extra-- > 0 && (*s & 0xC0) == 0x80) c = (c << 6) | (*s++ & 0x3F);
        out[n++] = c;
    }
    return n;
}

static int utf8_encode(const uint32_t *codes, int n, char *out)
{
    int len = 0;
    for (int i = 0; i < n; ++i) {
        const uint32_t c = codes[i];
        if (c < 0x80) {
            out[len++] = (char)c;
        } else if (c < 0x800) {
            out[len++] = (char)(0xC0 | (c >> 6));
            out[len++] = (char)(0x80 | (c & 0x3F));
        } else if (c < 0x10000) {
            out[len++] = (char)(0xE0 | (c >> 12));
            out[len++] = (char)(0x80 | ((c >> 6) & 0x3F));
            out[len++] = (char)(0x80 | (c & 0x3F));
        } else {
            out[len++] = (char)(0xF0 | (c >> 18));
            out[len++] = (char)(0x80 | ((c >> 12) & 0x3F));
            out[len++] = (char)(0x80 | ((c >> 6) & 0x3F));
            out[len++] = (char)(0x80 | (c & 0x3F));
        }
    }
    out[len] = 0;
    return len;
}

static bool is_space(uint32_t c) { return c == ' ' || (c >= '\t' && c <= '\r') || c == 0x85 || c == 0xA0; }

// str.strip(): [start, end) without whitespace at either end.
static void strip(const uint32_t *codes, int *start, int *end)
{
    while (*start < *end && is_space(codes[*start])) ++*start;
    while (*end > *start && is_space(codes[*end - 1])) --*end;
}

static bool is_pause(uint32_t c) { return c && strchr(",;:.!?", (int)c) != NULL && c < 0x80; }

typedef struct { int start, end; } span_t;

// Text longer than graph_a takes ([limit] symbols) is said in pieces, and a listener must not notice where. So the cuts
// are chosen for the whole text at once, for the least total cost: best between two sentences, then after a comma, and
// inside a phrase only when a sentence has no other place. There the start of a new phrase is best: a stressed word
// followed by one without a main stress mark (espeak leaves "and", "the", "who" ... unstressed), so "fifty pence | and
// bananas", not "fifty | pence and bananas". A lonely word sounds odd by itself, and each piece costs one more graph_a pass.
#define COST_PIECE 3
#define COST_COMMA 4
#define COST_PHRASE 24
#define COST_GAP 40
#define COST_INSIDE_WORD 1000
#define SHORT_PIECE 20          // symbols; a shorter piece costs half a point for each symbol it lacks

#define PRIMARY_STRESS 0x2C8u  // espeak's main stress mark

// Whether the word starting at [from] (up to the next space or [to]) has a main stress mark.
static bool word_stressed(const uint32_t *codes, int from, int to)
{
    for (int i = from; i < to && !is_space(codes[i]); ++i)
        if (codes[i] == PRIMARY_STRESS) return true;
    return false;
}

// Whether the word ending just before [at] (back to the previous space or [from]) has a main stress mark.
static bool word_before_stressed(const uint32_t *codes, int from, int at)
{
    for (int i = at - 1; i >= from && !is_space(codes[i]); --i)
        if (codes[i] == PRIMARY_STRESS) return true;
    return false;
}

typedef enum { MARK_NONE, MARK_COMMA, MARK_SENTENCE } mark_t;

static mark_t mark_before(const uint32_t *codes, int at)
{
    const uint32_t c = at > 0 ? codes[at - 1] : 0;
    return !is_pause(c) ? MARK_NONE : c == '.' || c == '!' || c == '?' ? MARK_SENTENCE : MARK_COMMA;
}

static int cut_cost(const uint32_t *codes, int at, int end)
{
    if (at == end) return 0;
    if (!is_space(codes[at])) return COST_INSIDE_WORD;
    const mark_t mark = mark_before(codes, at);
    if (mark != MARK_NONE) return mark == MARK_SENTENCE ? 0 : COST_COMMA;
    return word_before_stressed(codes, 0, at) && !word_stressed(codes, at + 1, end) ? COST_PHRASE : COST_GAP;
}

static int split(const uint32_t *codes, int n, int limit, span_t *pieces, int max_pieces)
{
    int begin = 0, end = n, count = 0;
    strip(codes, &begin, &end);
    if (end <= begin) return 0;
    int *cost = psram(sizeof(int) * 3 * (n + 1)), *from = cost + n + 1, *many = from + n + 1;
    if (!cost) return 0;
    // cost[i]: the cheapest way to cut everything before i, from[i]: where its last piece starts. If that takes more
    // pieces than there is room for, a piece is made dearer until it fits.
    for (int piece = COST_PIECE; piece < COST_INSIDE_WORD * 8; piece *= 4) {
        cost[begin] = many[begin] = 0;
        for (int i = begin + 1; i <= end; ++i) {
            const int here = cut_cost(codes, i, end) + piece;
            cost[i] = INT_MAX;
            for (int j = i - 1; j >= begin; --j) {
                int ps = j, pe = i;
                strip(codes, &ps, &pe);
                if (pe - ps > limit) break;
                if (pe == ps) continue;
                const int lacks = SHORT_PIECE - (pe - ps), sum = cost[j] + here + (lacks > 0 ? lacks / 2 : 0);
                if (cost[j] != INT_MAX && sum < cost[i]) cost[i] = sum, from[i] = j, many[i] = many[j] + 1;
            }
        }
        count = many[end];
        if (count <= max_pieces) break;
    }
    int at = end;
    for (int k = count - 1; k >= 0; --k, at = from[at]) {
        if (k >= max_pieces) continue;
        pieces[k] = (span_t){from[at], at};
        strip(codes, &pieces[k].start, &pieces[k].end);
    }
    heap_caps_free(cost);
    if (count <= max_pieces) return count;
    ESP_LOGW(TAG, "text longer than %d pieces: the rest is left out", max_pieces);
    return max_pieces;
}

static int symbol_id(uint32_t code)
{
    int lo = 0, hi = JENNY_N_SYMBOLS - 1;
    while (lo <= hi) {
        const int mid = (lo + hi) / 2;
        if (jenny_symbol_codes[mid] == code) return jenny_symbol_ids[mid];
        if (jenny_symbol_codes[mid] < code) lo = mid + 1; else hi = mid - 1;
    }
    return -1;
}

// jenny_text.token_ids(): known symbols to ids (others left out), blank 0 around and between them.
static int token_ids(const uint32_t *codes, int n, int16_t *ids, int max_ids)
{
    int count = 0;
    if (JENNY_ADD_BLANK && count < max_ids) ids[count++] = 0;
    for (int i = 0; i < n; ++i) {
        const int found = symbol_id(codes[i]);
        if (found < 0) continue;
        if (count + (JENNY_ADD_BLANK ? 2 : 1) > max_ids) break;
        ids[count++] = (int16_t)found;
        if (JENNY_ADD_BLANK) ids[count++] = 0;
    }
    return count;
}

// ---- clear P, T and K ------------------------------------------------------------------------------------

// The little puff of air of a P, T or K is what tells "peeling" from "feeling". Some of hers are as soft as an F, and a small
// speaker loses them. So no puff stays more than this below the sound that follows it; louder ones are left alone. It is what
// people do when they speak clearly, and it helps listeners more than making the sound longer.
#define PUFF_UNDER_DB 10.0f
#define PUFF_LIFT_MOST_DB 12.0f
#define PUFF_AFTER 12       // frames after it in which its vowel is looked for: less than the context around each chunk
#define PUFF_RAMP 64        // samples (4 ms)
static const uint32_t PUFFS[] = {'p', 't', 'k'};
static int16_t s_puffs[sizeof PUFFS / sizeof PUFFS[0]];

static bool has_puff(int16_t id)
{
    for (size_t i = 0; i < sizeof s_puffs / sizeof s_puffs[0]; ++i) if (s_puffs[i] == id) return true;
    return false;
}

// The loudest frame's power between two samples.
static float loudest(const float *sound, int from, int to)
{
    float most = 0;
    for (; from + s_hop <= to; from += s_hop / 2) {
        float power = 0;
        for (int i = from; i < from + s_hop; ++i) power += sound[i] * sound[i];
        if (power > most) most = power;
    }
    return most;
}

// sound: a run of the second half, [samples] long, whose first sample belongs to frame [first] of the piece.
static void lift_puffs(float *sound, int samples, int first, const int16_t *ids, const int32_t *frames, int n_ids)
{
    for (int t = 0, at = 0; t < n_ids; at += frames[t++]) {
        if (!has_puff(ids[t])) continue;
        const int blank = t + 1 < n_ids && ids[t + 1] == 0 ? frames[t + 1] : 0;
        int from = (at - first) * s_hop, to = from + (frames[t] + blank) * s_hop, end = to + PUFF_AFTER * s_hop;
        if (from < 0 || to > samples) continue;  // a part of it: outside the chunk's own frames, which have all of theirs
        if (end > samples) end = samples;
        const float puff = loudest(sound, from, to), want = loudest(sound, to, end) * powf(10.0f, -PUFF_UNDER_DB / 10.0f);
        if (puff <= 0 || puff >= want) continue;
        const float most = powf(10.0f, PUFF_LIFT_MOST_DB / 20.0f), needed = sqrtf(want / puff), gain = (needed < most ? needed : most) - 1.0f;
        for (int i = from; i < to; ++i) {
            const int edge = i - from < to - i ? i - from : to - i;
            sound[i] *= 1.0f + gain * (edge < PUFF_RAMP ? (float)edge / PUFF_RAMP : 1.0f);
        }
    }
}

// ---- beginnings made before they are needed ----------------------------------------------------------

// Two chunks: 1.7 s of sound after the silence she starts with. Enough to make the next one meanwhile (1.0 s).
#define MADE_CHUNKS 2
#define MADE_BYTES (MADE_CHUNKS * JENNY_CHUNK * JENNY_HOP * sizeof(int16_t))
#define MADE_LEAVE (320 * 1024)  // PSRAM that must stay free: her work on her longest answer needs 0.2 MB of it
#define MADE_SCALE 32767.0f      // as the speaker gets it

typedef struct {
    uint64_t seed;       // of the piece's phonemes (their SHA-256)
    double speed;
    int total, chunks;   // the piece's frames, and how many chunks of it are here; 0: nothing
    int16_t *sound;
} made_t;
static made_t s_made[JENNY_PLACES];

static uint64_t seed_of(const char *piece_utf8)  // SHA-256(piece)[:8], little-endian
{
    uint8_t digest[32];
    mbedtls_sha256((const uint8_t *)piece_utf8, strlen(piece_utf8), digest, 0);
    uint64_t seed = 0;
    for (int i = 7; i >= 0; --i) seed = (seed << 8) | digest[i];
    return seed;
}

static const made_t *find_made(uint64_t seed, double speed)
{
    for (int i = 0; i < JENNY_PLACES; ++i)
        if (s_made[i].chunks && s_made[i].seed == seed && s_made[i].speed == speed) return &s_made[i];
    return NULL;
}

// ---- one piece: voices.Jenny._speak_ids -------------------------------------------------------------

typedef struct {
    jenny_audio_fn on_audio;
    void *user;
    comb_notch_t comb;
    float *scratch;          // s_samples floats
    int64_t t_start;
    jenny_stats_t *stats;
    int samples;
    float *tail;             // the quiet end of a piece, until it is known what follows; TAIL samples
    int in_tail;
    bool joining;            // a piece went before, and nothing of the next one has been heard yet
    int pause;               // how much silence there should be between them
    float *head;             // the last quiet samples before the next piece's first sound; KEEP samples
    int in_head;
} out_t;

// Each piece is a little speech of its own: it starts and ends with silence, together about twice as long as the pause she
// makes at the same place inside a piece. So the silence at a join is taken off, and her own pause put there.
#define QUIET 0.004f                              // of full scale; her voice is around 0.1 to 0.27
#define TAIL (JENNY_SAMPLE_RATE * 6 / 10)
#define KEEP (JENNY_SAMPLE_RATE * 40 / 1000)      // left on both sides: a soft beginning or ending such as f or s

static void emit(out_t *out, const float *audio, int count)
{
    while (count > 0) {
        const int n = count < s_samples ? count : s_samples;
        memcpy(out->scratch, audio, sizeof(float) * n);
        comb_notch_run(&out->comb, out->scratch, (size_t)n);
        if (out->samples == 0 && out->stats) out->stats->first_audio_us = esp_timer_get_time() - out->t_start;
        out->on_audio(out->scratch, n, out->user);
        out->samples += n;
        audio += n;
        count -= n;
    }
}

static void emit_silence(out_t *out, int count)
{
    static const float zeros[256];
    while (count > 0) {
        const int n = count < 256 ? count : 256;
        emit(out, zeros, n);
        count -= n;
    }
}

// A piece's sound, [left] samples of it still to come after these.
static void emit_piece(out_t *out, const float *audio, int count, int left)
{
    if (out->joining) {                           // leave out the silence before the first sound
        int first = 0;
        while (first < count && fabsf(audio[first]) < QUIET) ++first;
        const int from_here = first < KEEP ? first : KEEP;
        const int before = out->in_head < KEEP - from_here ? out->in_head : KEEP - from_here;
        if (first == count) {
            memmove(out->head, out->head + out->in_head - before, sizeof(float) * before);
            memcpy(out->head + before, audio + first - from_here, sizeof(float) * from_here);
            out->in_head = before + from_here;
            if (out->stats) out->stats->left_out += count;
            return;
        }
        emit_silence(out, out->pause - before - from_here);
        if (out->stats && out->pause > before + from_here) out->stats->left_out -= out->pause - before - from_here;
        emit(out, out->head + out->in_head - before, before);
        audio += first - from_here, count -= first - from_here;
        if (out->stats) out->stats->left_out += first - from_here - before;
        out->in_head = 0;
        out->joining = false;
    }
    if (left < TAIL) {                            // near the end: hold back what is quiet
        int loud = count;
        while (loud > 0 && fabsf(audio[loud - 1]) < QUIET) --loud;
        if (count - loud + (loud ? 0 : out->in_tail) > TAIL) loud = count;
        if (loud) {
            emit(out, out->tail, out->in_tail);
            emit(out, audio, loud);
            out->in_tail = 0;
        }
        memcpy(out->tail + out->in_tail, audio + loud, sizeof(float) * (count - loud));
        out->in_tail += count - loud;
    } else {
        emit(out, audio, count);
    }
}

// The piece is over. pause: the silence wanted before the next one, or -1 if there is none.
static void end_piece(out_t *out, int pause)
{
    const int keep = pause < 0 || out->in_tail < KEEP ? out->in_tail : KEEP;
    emit(out, out->tail, keep);
    if (out->stats) out->stats->left_out += out->in_tail - keep;
    out->in_tail = 0;
    out->joining = pause >= 0;
    out->pause = pause - keep;
    // The speaker gets the pause now, all but what the next piece may fill itself: it plays on while that one is made.
    const int now = out->joining ? out->pause - KEEP : 0;
    if (now > 0) {
        emit_silence(out, now);
        out->pause -= now;
        if (out->stats) out->stats->left_out -= now;
    }
}

// The part of a piece that was made before. Returns how many chunks that is.
static int emit_made(const made_t *made, out_t *out)
{
    const int most = JENNY_CHUNK * s_hop, all = made->total * s_hop;
    float *sound = psram(sizeof(float) * most);
    if (!sound) return 0;
    if (out->stats) {
        out->stats->made = made->chunks;
        out->stats->frames[0] = made->total;
        out->stats->at_chunk = made->chunks;
    }
    for (int c = 0; c < made->chunks; ++c) {
        const int left = all - c * most, count = left < most ? left : most;
        for (int i = 0; i < count; ++i) sound[i] = made->sound[c * most + i] / MADE_SCALE;
        emit_piece(out, sound, count, left - count);
    }
    heap_caps_free(sound);
    return made->chunks;
}

// into: make only the beginning, and keep it there (out is NULL then).
static esp_err_t speak_piece(const char *piece_utf8, const int16_t *ids, int n_ids, int lead_in, double speed,
                             out_t *out, int index, made_t *into, bool (*stop)(void))
{
    jenny_stats_t *st = out ? out->stats : NULL;
    const uint64_t seed = seed_of(piece_utf8);
    const made_t *made = index == 0 && lead_in == JENNY_LEAD_IN && !into ? find_made(seed, speed) : NULL;
    const int done = made ? emit_made(made, out) : 0;
    if (made && done * JENNY_CHUNK >= made->total) return ESP_OK;  // all of it was there
    const int C = s_channels;
    esp_err_t err = ESP_ERR_NO_MEM;
    float *const m_p = s_mean, *const logs_p = s_spread, *const window = s_view;
    float *logw = psram(sizeof(float) * n_ids);
    int32_t *frames = psram(sizeof(int32_t) * n_ids);
    float *z_p = NULL;
    if (!logw || !frames) goto done;

    // m_p, logs_p, logw = encoder.run(...)
    const unsigned before = atomic_load(&s_disturbed);
    int64_t t0 = esp_timer_get_time();
    ga_api_run(ids, n_ids, m_p, logs_p, logw);
    int64_t t1 = esp_timer_get_time();

    // frames = ceil(exp(logw) * x_mask * length_scale)   (float32, as numpy)
    const float length_scale = (float)JENNY_LENGTH_SCALE;
    for (int t = 0; t < n_ids; ++t) {
        float v = expf(logw[t]);
        v = v * 1.0f;
        v = v * length_scale;
        frames[t] = (int32_t)ceilf(v);
    }
    // frames = jenny_text.retime(frames, speed): ends = round(cumsum / speed), diff, at least 1
    if (speed != 1.0) {
        int64_t sum = 0;
        int64_t prev_end = 0;
        for (int t = 0; t < n_ids; ++t) {
            sum += frames[t];
            const int64_t end = (int64_t)nearbyint((double)sum / speed);  // np.round: half to even
            const int64_t d = end - prev_end;
            prev_end = end;
            frames[t] = (int32_t)(d > 1 ? d : 1);
        }
    }
    frames[0] += lead_in;  // the pause before she speaks stays as measured, whatever her pace

    int total = 0;
    for (int t = 0; t < n_ids; ++t) total += frames[t];

    // seed = SHA-256(piece)[:8], little-endian; noise = default_rng(seed).standard_normal((C, total))
    jenny_rng_t rng;
    jenny_rng_seed(&rng, seed);

    z_p = total <= MOST_FRAMES ? s_shape : psram(sizeof(float) * C * total);
    if (!z_p) goto done;
    const float noise_scale = (float)JENNY_NOISE_SCALE;
    uint64_t noise_hash = FNV_OFFSET;
    for (int c = 0; c < C; ++c) {
        float *row = &z_p[c * total];
        int f = 0;
        for (int t = 0; t < n_ids; ++t) {
            const float mean = m_p[c * n_ids + t];
            const float spread = expf(logs_p[c * n_ids + t]);
            for (int k = 0; k < frames[t]; ++k, ++f) {
                const float noise = (float)jenny_rng_standard_normal(&rng);
                noise_hash = fnv1a(noise_hash, &noise, sizeof noise);
                // z_p = mean + noise * spread * noise_scale   (float32, numpy's order)
                const float scaled = (noise * spread) * noise_scale;
                row[f] = mean + scaled;
            }
        }
    }
    int64_t t2 = esp_timer_get_time();
    if (st && before == atomic_load(&s_disturbed)) {
        st->own_piece_us += t2 - t0;
        ++st->own_piece_runs;
    }

    if (st && index < JENNY_MAX_PIECES) {
        st->seed[index] = seed;
        st->tokens[index] = n_ids;
        st->frames[index] = total;
        st->frames_fnv[index] = fnv1a(FNV_OFFSET, frames, sizeof(int32_t) * n_ids);
        st->noise_fnv[index] = noise_hash;
    }

    // graph_b chunk by chunk over z_p padded with ctx repeats of its first frame before and
    // ctx + chunk repeats of its last frame after; keep each run's middle chunk x hop samples.
    const int chunk = JENNY_CHUNK, ctx = JENNY_CTX;
    int64_t gb_us = 0;
    int runs = 0;
    for (int start = done * chunk; start < total && !(into ? runs == MADE_CHUNKS || stop() : atomic_load(&s_stop)); start += chunk) {
        for (int c = 0; c < C; ++c) {
            const float *row = &z_p[c * total];
            float *w = &window[c * s_window];
            for (int j = 0; j < s_window; ++j) {
                const int p = start + j;
                const int src = p < ctx ? 0 : (p - ctx < total ? p - ctx : total - 1);
                w[j] = row[src];
            }
        }
        const unsigned others = atomic_load(&s_disturbed);
        const int64_t tb = esp_timer_get_time();
        float *sound = gb_api_run(window);
        const int64_t took = esp_timer_get_time() - tb;
        gb_us += took;
        if (st && others == atomic_load(&s_disturbed)) {
            st->own_chunk_us += took;
            ++st->own_chunk_runs;
        }
        lift_puffs(sound, s_window * s_hop, start - ctx, ids, frames, n_ids);
        ++runs;
        int count = chunk * s_hop;
        const int left = (total - start) * s_hop;
        if (count > left) count = left;
        if (into) {
            int16_t *to = into->sound + (size_t)start * s_hop;
            for (int i = 0; i < count; ++i) {
                const float v = sound[ctx * s_hop + i] * MADE_SCALE;
                to[i] = (int16_t)lrintf(v > MADE_SCALE ? MADE_SCALE : v < -MADE_SCALE ? -MADE_SCALE : v);
            }
            continue;
        }
        if (st) st->at_piece = index, st->at_chunk = start / chunk + 1;
        emit_piece(out, sound + ctx * s_hop, count, left - count);
    }

    if (st) {
        st->graph_a_us += t1 - t0;
        st->plan_us += t2 - t1;
        st->graph_b_us += gb_us;
        ++st->graph_a_runs;
        st->graph_b_runs += runs;
    }
    err = ESP_OK;
    if (into) {
        const int all = (total + chunk - 1) / chunk, wanted = all < MADE_CHUNKS ? all : MADE_CHUNKS;
        if (runs < wanted) err = ESP_ERR_INVALID_STATE;  // given up
        else *into = (made_t){seed, speed, total, runs, into->sound};
    }

done:
    heap_caps_free(logw);
    heap_caps_free(frames);
    if (z_p != s_shape) heap_caps_free(z_p);
    if (err != ESP_OK) ESP_LOGE(TAG, "not enough memory for a piece of %d tokens", n_ids);
    return err;
}

void jenny_voice_go(void) { atomic_store(&s_stop, false); }
void jenny_voice_stop(void) { atomic_store(&s_stop, true); }
void jenny_voice_disturbed(void) { atomic_fetch_add(&s_disturbed, 1); }
bool jenny_voice_stopped(void) { return atomic_load(&s_stop); }

// ---- public -------------------------------------------------------------------------------------------

esp_err_t jenny_voice_init(void)
{
    if (s_ready) return ESP_OK;
    if (ga_api_init() != 0 || gb_api_init() != 0) {
        ESP_LOGE(TAG, "not enough memory for Jenny's graphs");
        return ESP_ERR_NO_MEM;
    }
    s_max_tokens = ga_api_max_tokens();
    s_channels = ga_api_channels();
    s_window = gb_api_window();
    s_samples = gb_api_samples();
    s_hop = s_samples / s_window;
    if (gb_api_channels() != s_channels || s_window != JENNY_CHUNK + 2 * JENNY_CTX || s_hop != JENNY_HOP) {
        ESP_LOGE(TAG, "graph_a/graph_b sizes do not match jenny_settings.h");
        return ESP_ERR_INVALID_SIZE;
    }
    s_mean = room_take(ROOM_SPEECH, sizeof(float) * s_channels * s_max_tokens);
    s_spread = room_take(ROOM_SPEECH, sizeof(float) * s_channels * s_max_tokens);
    s_view = room_take(ROOM_SPEECH, sizeof(float) * s_channels * s_window);
    s_shape = room_take(ROOM_SPEECH, sizeof(float) * s_channels * MOST_FRAMES);
    if (!s_mean || !s_spread || !s_view || !s_shape) return ESP_ERR_NO_MEM;
    for (size_t i = 0; i < sizeof PUFFS / sizeof PUFFS[0]; ++i) s_puffs[i] = (int16_t)symbol_id(PUFFS[i]);
    s_ready = true;
    return ESP_OK;
}

int jenny_voice_pieces(const char *phonemes, int *lengths)
{
    if (!s_ready || !phonemes) return 0;
    const int max_codes = (int)strlen(phonemes) + 1;
    uint32_t *codes = psram(sizeof(uint32_t) * max_codes);
    if (!codes) return 0;
    const int n = utf8_decode(phonemes, codes, max_codes);
    const int limit = JENNY_ADD_BLANK ? (s_max_tokens - 1) / 2 : s_max_tokens;
    span_t pieces[JENNY_MAX_PIECES];
    const int count = split(codes, n, limit, pieces, JENNY_MAX_PIECES);
    for (int i = 0; i < count; ++i) lengths[i] = pieces[i].end - pieces[i].start;
    heap_caps_free(codes);
    return count;
}

static int token_limit(void) { return JENNY_ADD_BLANK ? (s_max_tokens - 1) / 2 : s_max_tokens; }

bool jenny_voice_prepare(int place, const char *phonemes, double speed, bool (*stop)(void))
{
    if (!s_ready || !phonemes || place < 0 || place >= JENNY_PLACES) return false;
    made_t *made = &s_made[place];
    if (!made->sound) {
        if (heap_caps_get_free_size(MALLOC_CAP_SPIRAM) < MADE_LEAVE + MADE_BYTES) return false;  // this board has no more room
        made->sound = psram(MADE_BYTES);
        if (!made->sound) return false;
    }
    made->chunks = 0;
    const int max_codes = (int)strlen(phonemes) + 1;
    uint32_t *codes = psram(sizeof(uint32_t) * max_codes);
    char *piece_utf8 = psram((size_t)max_codes * 4 + 1);
    int16_t *ids = psram(sizeof(int16_t) * s_max_tokens);
    bool good = codes && piece_utf8 && ids;
    if (good) {
        span_t pieces[JENNY_MAX_PIECES];
        good = split(codes, utf8_decode(phonemes, codes, max_codes), token_limit(), pieces, JENNY_MAX_PIECES) > 0;
        if (good) {
            const span_t p = pieces[0];
            const int n_ids = token_ids(&codes[p.start], p.end - p.start, ids, s_max_tokens);
            utf8_encode(&codes[p.start], p.end - p.start, piece_utf8);
            good = n_ids > 1 && speak_piece(piece_utf8, ids, n_ids, JENNY_LEAD_IN, speed, NULL, 0, made, stop) == ESP_OK;
        }
    }
    heap_caps_free(codes);
    heap_caps_free(piece_utf8);
    heap_caps_free(ids);
    return good;
}

esp_err_t jenny_voice_say(const char *phonemes, double speed, jenny_audio_fn on_audio, void *user,
                          jenny_stats_t *stats)
{
    if (!s_ready || !phonemes || !on_audio) return ESP_ERR_INVALID_STATE;
    if (stats) memset(stats, 0, sizeof *stats);

    const int max_codes = (int)strlen(phonemes) + 1;
    uint32_t *codes = psram(sizeof(uint32_t) * max_codes);
    char *piece_utf8 = psram((size_t)max_codes * 4 + 1);
    int16_t *ids = psram(sizeof(int16_t) * s_max_tokens);
    out_t out = {.on_audio = on_audio, .user = user, .stats = stats, .t_start = esp_timer_get_time()};
    out.scratch = psram(sizeof(float) * s_samples);
    out.tail = psram(sizeof(float) * TAIL);
    out.head = psram(sizeof(float) * KEEP);
    esp_err_t err = ESP_ERR_NO_MEM;
    if (!codes || !piece_utf8 || !ids || !out.scratch || !out.tail || !out.head) goto done;
    if ((err = comb_notch_init(&out.comb, JENNY_SEAM_PERIOD, JENNY_NOTCH_Q)) != ESP_OK) goto done;

    const int n = utf8_decode(phonemes, codes, max_codes);
    // limit = jenny_text.most_phonemes(max_tokens, add_blank)
    const int limit = JENNY_ADD_BLANK ? (s_max_tokens - 1) / 2 : s_max_tokens;
    span_t pieces[JENNY_MAX_PIECES];
    const int n_pieces = split(codes, n, limit, pieces, JENNY_MAX_PIECES);
    static const float PAUSE[] = {[MARK_NONE] = JENNY_PAUSE_NONE, [MARK_COMMA] = JENNY_PAUSE_COMMA, [MARK_SENTENCE] = JENNY_PAUSE_SENTENCE};
    int spoken = 0;

    for (int index = 0; index < n_pieces && err == ESP_OK && !atomic_load(&s_stop); ++index) {
        const span_t p = pieces[index];
        const int n_ids = token_ids(&codes[p.start], p.end - p.start, ids, s_max_tokens);
        if (n_ids <= 1) continue;
        utf8_encode(&codes[p.start], p.end - p.start, piece_utf8);
        // Only the first piece starts the sentence, so only it waits before speaking.
        err = speak_piece(piece_utf8, ids, n_ids, index == 0 ? JENNY_LEAD_IN : 0, speed, &out, spoken, NULL, NULL);
        end_piece(&out, index + 1 < n_pieces ? (int)(PAUSE[mark_before(codes, p.end)] * JENNY_SAMPLE_RATE / speed) : -1);
        ++spoken;
    }
    if (stats) {
        stats->pieces = spoken;
        stats->samples = out.samples;
    }
    comb_notch_free(&out.comb);

done:
    heap_caps_free(codes);
    heap_caps_free(piece_utf8);
    heap_caps_free(ids);
    heap_caps_free(out.scratch);
    heap_caps_free(out.tail);
    heap_caps_free(out.head);
    return err;
}
