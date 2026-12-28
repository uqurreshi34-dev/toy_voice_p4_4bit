// The whole ear: sound in, words out. No network, no PC.
#pragma once
#include <stddef.h>
#include <stdint.h>

typedef struct {
    int64_t features_us, front_us, body_us, words_us;
    int parts;  // 1, or more for sound longer than ear_listen_part_samples()
} EarTimes;

// Sets the working memory aside. 0 when all is well; call once.
int ear_listen_init(void);

// While someone is still speaking, saves time later: does the part of the work that more sound cannot change.
// ear_listen_new() first, whenever new sound starts in the same place.
void ear_listen_new(void);
void ear_listen_ahead(const int16_t *sound, int samples);

// The longest sound heard in one go, in samples at 16 kHz. Anything longer is cut at quiet moments.
int ear_listen_part_samples(void);

// Writes what was said into text (UTF-8, always ended). Sound of any length: the work grows with it.
// quiet_after: 1 when the sound already ends in about half a second of quiet, 0 when it may stop dead. The ear needs
// quiet after the last word, and makes up what is missing.
// stop (may be NULL) is asked now and then: when it says yes, the work ends there and text means nothing.
// 0 when done, -1 if there is no sound, EAR_STOPPED if told to stop.
#define EAR_STOPPED 1
int ear_listen(const int16_t *sound, int samples, char *text, size_t text_size, int quiet_after, EarTimes *times,
               int (*stop)(void));
