// Takes her own voice out of what the microphone hears, so that a child can be heard while she speaks. It learns how her
// voice travels from the speaker to the microphone and takes that away (SpeexDSP's echo canceller, components/speexdsp).
// No hardware in here.
#pragma once
#include <stdbool.h>
#include <stdint.h>

bool echo_start(int rate);   // false: no memory. What it learnt before is forgotten
void echo_stop(void);
// played: what the speaker played at the same moment. count: a multiple of echo_step().
void echo_clean(const int16_t *microphone, const int16_t *played, int16_t *clean, int count);
int echo_step(void);
