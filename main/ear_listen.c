// The ear's four steps: features, the front in windows, the body (16 layers and the last step), words.
//
// Only as much is worked out as there is sound. The front looks a few frames either way, so it runs on short
// windows that overlap by one output: the same answer as in one go, in a fraction of the memory.
#include "ear_listen.h"
#include <math.h>
#include <string.h>
#include "ear_features.h"
#include "ear_model.h"
#include "ear_vocab.h"
#include "ear_weights.h"  // sizes, and ear_body.h
#include "room.h"
#include "esp_timer.h"

#define OVERLAP 1               // a window's first output leans on frames before it: taken from the window before
// The model mishears endings when sound stops dead: it was trained on clips with quiet around them. So the last
// frame is held a little longer. Measured on children's clips from a training set: words wrong 35.4% with 0.32 s,
// 34.1% with 0.64 s, 33.2% with 0.96 s, 31.9% with 1.28 s, and 32.0% when always filled up to 5 s.
#define TAIL_FRAMES 128
// Live sound ends in real quiet (what it takes to notice that the speech has stopped): then 0.32 s does as well as
// 1.28 s (words wrong 41.8% against 42.4%, 30.2% against 29.6%, and 49.9% against 49.8% on 130 children each).
#define TAIL_FRAMES_AFTER_QUIET 32
#define QUIET (EAR_SAMPLE_RATE / 10)  // a cut is made in the middle of the quietest 0.1 s

_Static_assert(EAR_VOCAB_SIZE == EAR_TOKENS, "the vocabulary and the weights are from different models");

static float *sound_features;  // [EAR_BANDS][frames of this part]
static float *sheet;           // the front's output: [steps][EAR_WIDTH]
static int16_t best[EAR_BODY_MAX_STEPS];
static int window, window_steps, squeeze, max_frames;

int ear_listen_init(void)
{
    if (ear_front.init() || ear_body_init()) return -1;
    window = ear_front.input_size / EAR_BANDS;
    window_steps = ear_front.output_size / EAR_WIDTH;
    squeeze = window / window_steps;
    max_frames = EAR_BODY_MAX_STEPS * squeeze;
    if ((size_t)window * EAR_BANDS != ear_front.input_size || (size_t)window_steps * EAR_WIDTH != ear_front.output_size
        || window_steps * squeeze != window || window > max_frames || TAIL_FRAMES * 2 > max_frames)
        return -2;  // the front and the body were not made for each other
    sound_features = room_take(ROOM_EAR, sizeof(float) * EAR_BANDS * max_frames);
    sheet = room_take(ROOM_EAR, sizeof(float) * EAR_WIDTH * EAR_BODY_MAX_STEPS);
    return sound_features && sheet && !ear_features_init(max_frames) ? 0 : -3;
}

void ear_listen_new(void) { ear_features_forget(); }
void ear_listen_ahead(const int16_t *sound, int samples) { ear_features_ahead(sound, samples); }

int ear_listen_part_samples(void) { return (max_frames - TAIL_FRAMES) * EAR_HOP; }

static int run_front(int frames, int steps, int (*stop)(void))
{
    for (int done = 0; done < steps;) {
        if (stop && stop()) return 0;
        int first = done ? done - OVERLAP : 0;
        if (first > steps - window_steps) first = steps - window_steps;  // the last window ends with the sound
        float *in = ear_front.input();
        for (int b = 0; b < EAR_BANDS; ++b)
            memcpy(in + b * window, sound_features + b * frames + first * squeeze, sizeof(float) * window);
        ear_front.run();
        const int skip = done - first;
        memcpy(sheet + (size_t)done * EAR_WIDTH, ear_front.output() + (size_t)skip * EAR_WIDTH,
               sizeof(float) * (window_steps - skip) * EAR_WIDTH);
        done = first + window_steps;
    }
    return 1;
}

// Adds the words of one part to text; repeats and blanks dropped. Returns the new length.
static size_t write_words(int steps, char *text, size_t used, size_t size)
{
    int last = EAR_VOCAB_BLANK;
    int started = 0;
    for (int t = 0; t < steps; ++t) {
        const int token = best[t];
        if (token != last && token != EAR_VOCAB_BLANK) {
            const char *piece = ear_vocab[token];
            if (!started) {  // a new part starts a new word; the first one starts without a space
                if (*piece == ' ') ++piece;
                if (used && used + 1 < size) text[used++] = ' ';
                started = 1;
            }
            const size_t n = strlen(piece);
            if (used + n + 1 > size) break;
            memcpy(text + used, piece, n);
            used += n;
        }
        last = token;
    }
    text[used] = '\0';
    return used;
}

// Where to cut sound that is too long for one go: the middle of the quietest 0.1 s in the last 40% of a part.
static int quiet_cut(const int16_t *sound, int longest)
{
    int64_t energy = 0, least = INT64_MAX;
    int cut = longest;
    const int from = longest * 3 / 5;
    for (int i = from; i < longest; ++i) {
        energy += (int32_t)sound[i] * sound[i];
        if (i - from >= QUIET) energy -= (int32_t)sound[i - QUIET] * sound[i - QUIET];
        if (i - from + 1 >= QUIET && energy <= least) {
            least = energy;
            cut = i + 1 - QUIET / 2;
        }
    }
    return cut;
}

// The new length of text, or -1 if told to stop.
static int listen_part(const int16_t *sound, int samples, int tail, char *text, size_t used, size_t text_size, EarTimes *times,
                       int (*stop)(void))
{
    const int heard = ear_feature_frames(samples);
    if (heard < 1) return used;
    // The sound and its tail, up to a whole step, and at least one window.
    int frames = (heard + tail + squeeze - 1) / squeeze * squeeze;
    if (frames < window) frames = window;
    if (frames > max_frames) frames = max_frames;
    const int steps = frames / squeeze;

    const int64_t t0 = esp_timer_get_time();
    ear_features(sound, samples, sound_features, frames);
    for (int b = 0; b < EAR_BANDS; ++b) {  // after the sound: its last frame, held
        float *band = sound_features + b * frames;
        for (int t = heard; t < frames; ++t) band[t] = band[heard - 1];
    }
    const int64_t t1 = esp_timer_get_time();
    if (!run_front(frames, steps, stop)) return -1;
    const int64_t t2 = esp_timer_get_time();
    if (!ear_body_run(sheet, steps, best, stop)) return -1;
    const int64_t t3 = esp_timer_get_time();
    used = write_words(steps, text, used, text_size);
    times->features_us += t1 - t0;
    times->front_us += t2 - t1;
    times->body_us += t3 - t2;
    times->words_us += esp_timer_get_time() - t3;
    times->parts++;
    return used;
}

int ear_listen(const int16_t *sound, int samples, char *text, size_t text_size, int quiet_after, EarTimes *times,
               int (*stop)(void))
{
    if (!text_size) return -1;
    text[0] = '\0';
    if (ear_feature_frames(samples) < 1) return -1;
    EarTimes spent = {0};
    const int longest = ear_listen_part_samples();
    size_t used = 0;
    while (samples > 0) {
        const int part = samples > longest ? quiet_cut(sound, longest) : samples;
        const int tail = quiet_after && part == samples ? TAIL_FRAMES_AFTER_QUIET : TAIL_FRAMES;
        const int length = listen_part(sound, part, tail, text, used, text_size, &spent, stop);
        if (length < 0) return EAR_STOPPED;
        used = length;
        sound += part;
        samples -= part;
    }
    if (times) *times = spent;
    return 0;
}
