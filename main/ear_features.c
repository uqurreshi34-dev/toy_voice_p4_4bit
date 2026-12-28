// Log-mel features, as the ear was taught with them: frames mirrored at the clip's ends, mean removed, pre-emphasis,
// window, power spectrum, bands, natural log. Every number that shapes them comes from ear_sound.h, which is made from the
// same file as the training's (tools/ear_sound.py). Sound rules other than the ear's own do not build.
#include "esp_attr.h"
#define EAR_SOUND_TABLES DRAM_ATTR
#include "ear_features.h"
#include <float.h>
#include <math.h>
#include <stdbool.h>
#include <string.h>
#include "ear_weights.h"
#include "esp_heap_caps.h"
#include "two_cores.h"

#define FRAME EAR_FRAME
#define FFT EAR_FFT

_Static_assert(EAR_SOUND_IS == EAR_TAUGHT_WITH, "this ear was taught with other sound rules than ear_sound.h: run tools/make_ear.py");
_Static_assert(FRAME <= FFT && !(FFT & (FFT - 1)), "the spectrum needs a power of two, no shorter than a frame");

static float cosine[FFT / 2], sine[FFT / 2];

static void prepare(void)
{
    static bool ready;
    if (ready) return;
    const double pi = 3.14159265358979323846;
    for (int i = 0; i < FFT / 2; ++i) {
        cosine[i] = (float)cos(2 * pi * i / FFT);
        sine[i] = (float)sin(2 * pi * i / FFT);
    }
    ready = true;
}

static void fft(float *re, float *im)
{
    for (int i = 1, j = 0; i < FFT; ++i) {
        int bit = FFT >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) {
            const float t = re[i];
            re[i] = re[j];
            re[j] = t;  // the imaginary part is still all zero
        }
    }
    for (int len = 2; len <= FFT; len <<= 1) {
        const int half = len / 2, stride = FFT / len;
        for (int start = 0; start < FFT; start += len) {
            for (int k = 0; k < half; ++k) {
                const float c = cosine[k * stride], s = -sine[k * stride];
                const int a = start + k, b = a + half;
                const float xr = re[b] * c - im[b] * s, xi = re[b] * s + im[b] * c;
                re[b] = re[a] - xr;
                im[b] = im[a] - xi;
                re[a] += xr;
                im[a] += xi;
            }
        }
    }
}

// Frames worked out while the sound was still coming in: [frame][EAR_BANDS], for the sound at ahead_sound.
static float *ahead;
static int ahead_room, ahead_frames;
static const int16_t *ahead_sound;

typedef struct {
    const int16_t *sound;
    float *out;  // band b of frame t goes to out[t * per_frame + b * per_band]
    int samples, per_frame, per_band, first, end;
} Job;

static int frame_start(int t) { return t * EAR_HOP + EAR_HOP / 2 - FRAME / 2; }

static void one_frame(const Job *j, int t)
{
    float re[FFT] = {0}, im[FFT] = {0};
    const int start = frame_start(t);
    float sum = 0;
    for (int i = 0; i < FRAME; ++i) {
        int at = start + i;
        while (at < 0 || at >= j->samples) at = at < 0 ? -at - 1 : 2 * j->samples - 1 - at;
        re[i] = j->sound[at];
        sum += re[i];
    }
    const float mean = sum / FRAME;
    for (int i = 0; i < FRAME; ++i) re[i] -= mean;
    for (int i = FRAME - 1; i > 0; --i) re[i] -= EAR_PRE_EMPHASIS * re[i - 1];
    re[0] -= EAR_PRE_EMPHASIS * re[0];
    for (int i = 0; i < FRAME; ++i) re[i] *= ear_window[i];
    fft(re, im);

    const float *weight = ear_band_weights;
    for (int b = 0; b < EAR_BANDS; ++b) {
        float energy = 0;
        const int first = ear_band_first[b];
        for (int k = 0; k < ear_band_points[b]; ++k)
            energy += *weight++ * (re[first + k] * re[first + k] + im[first + k] * im[first + k]);
        j->out[t * j->per_frame + b * j->per_band] = logf(energy > FLT_EPSILON ? energy : FLT_EPSILON);
    }
}

static void half_of_frames(void *arg, int part)
{
    const Job *j = (const Job *)arg;
    const int mid = (j->first + j->end) / 2;
    for (int t = part ? mid : j->first; t < (part ? j->end : mid); ++t) one_frame(j, t);
}

int ear_feature_frames(int samples) { return (samples + EAR_HOP / 2) / EAR_HOP; }

// How many frames use nothing past the end of this much sound: more sound will not change them.
static int whole_frames(int samples)
{
    const int n = (samples - frame_start(0) - FRAME) / EAR_HOP + 1;
    return samples < frame_start(0) + FRAME ? 0 : n;
}

int ear_features_init(int most_frames)
{
    ahead = heap_caps_malloc(sizeof(float) * EAR_BANDS * most_frames, MALLOC_CAP_SPIRAM);
    ahead_room = ahead ? most_frames : 0;
    prepare();
    return ahead ? 0 : -1;
}

void ear_features_forget(void)
{
    ahead_frames = 0;
    ahead_sound = NULL;
}

void ear_features_ahead(const int16_t *sound, int samples)
{
    if (sound != ahead_sound) ahead_frames = 0;
    ahead_sound = sound;
    int end = whole_frames(samples);
    if (end > ahead_room) end = ahead_room;
    if (end <= ahead_frames) return;
    Job job = {sound, ahead, samples, EAR_BANDS, 1, ahead_frames, end};
    two_cores_run(half_of_frames, &job);
    ahead_frames = end;
}

typedef struct {
    float *out;
    int frames, stride, ready;
} Level;

// Each band: the frames made ahead put in place, then the whole band to mean 0 and spread 1.
static void half_of_bands(void *arg, int part)
{
    const Level *l = (const Level *)arg;
    const int mid = EAR_BANDS / 2, frames = l->frames;
    for (int b = part ? mid : 0; b < (part ? EAR_BANDS : mid); ++b) {
        float *x = l->out + b * l->stride;
        for (int t = 0; t < l->ready; ++t) x[t] = ahead[t * EAR_BANDS + b];
        // Around the first value, so that single precision is plenty.
        const float base = x[0];
        float sum = 0, squares = 0;
        for (int t = 0; t < frames; ++t) {
            const float d = x[t] - base;
            sum += d;
            squares += d * d;
        }
        const float mean = sum / frames, variance = squares / frames - mean * mean;
        const float scale = 1.0f / (sqrtf(variance > 0 ? variance : 0) + 1e-5f);
        for (int t = 0; t < frames; ++t) x[t] = (x[t] - base - mean) * scale;
    }
}

void ear_features(const int16_t *sound, int samples, float *out, int stride)
{
    prepare();
    const int frames = ear_feature_frames(samples);
    if (frames < 1) return;
    int ready = sound == ahead_sound ? ahead_frames : 0;
    if (ready > whole_frames(samples)) ready = whole_frames(samples);  // the sound was cut: its last frames differ
    Job job = {sound, out, samples, 1, stride, ready, frames};
    two_cores_run(half_of_frames, &job);
    Level level = {out, frames, stride, ready};
    two_cores_run(half_of_bands, &level);
}
