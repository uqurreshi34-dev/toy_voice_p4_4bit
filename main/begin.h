// Where the child's sentence begins in the sound, so that the ear does not work through the wake word and the quiet
// before it. Told by loudness, measured against this voice and this room. No hardware in here.
#pragma once

#define BEGIN_NONE (-1)

// sound: from before the wake word on. woken: the sample at which the wake word was noticed; it is over by then, give or
// take a moment. room: how loud (RMS) it was before anyone spoke. The sample to start at: in the short silence between
// the two. BEGIN_NONE: they were said in one breath, and a cut would go through a word.
int begin_after_wake(const short *sound, int samples, int woken, int rate, int room);
