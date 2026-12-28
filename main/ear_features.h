// Sound -> what the ear reads: 80 log-mel bands every 10 ms, each band scaled over the clip.
#pragma once
#include <stdint.h>

#include "ear_sound.h"  // sizes, shared with the training

// Room for features made ahead of time, for up to this many frames. 0 when it could be set aside.
int ear_features_init(int most_frames);

// While sound is still coming in: works out the frames that more sound cannot change, so that ear_features() on the
// same sound finds them done. Call it as often as there is time; the same numbers come out either way.
// ear_features_forget() before other sound is put in the same place.
void ear_features_ahead(const int16_t *sound, int samples);
void ear_features_forget(void);

// Frames a clip of this many samples gives.
int ear_feature_frames(int samples);

// out[band * stride + frame], for frame 0 .. ear_feature_frames(samples) - 1. stride >= that many frames.
void ear_features(const int16_t *sound, int samples, float *out, int stride);
