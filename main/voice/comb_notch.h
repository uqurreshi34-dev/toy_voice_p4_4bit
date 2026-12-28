/* Comb-notch postfilter for Jenny's audio: the C twin of jenny_text.comb_notch on the PC.
 *
 * Takes out the faint steady tones at every multiple of sample_rate / period that the
 * vocoder's band joins leave behind:  y[n] = b0 * (x[n] - x[n-N]) + alpha * y[n-N].
 * The state carries across calls, so a sentence can be fed chunk by chunk and come out
 * the same as filtering it in one go. Sums run in double, as numpy does on the PC, so the
 * float output matches the PC sample for sample. */
#pragma once

#include <stddef.h>
#include "esp_err.h"

typedef struct {
    int period;        /* N: samples between band joins (subbands x iSTFT hop) */
    int phase;         /* position of the next sample within the period */
    double b0;
    double alpha;
    double *last_in;   /* x[n-N] for each phase */
    double *last_out;  /* y[n-N] for each phase */
} comb_notch_t;

/* q <= 0 or period < 2 makes a pass-through filter (as on the PC). */
esp_err_t comb_notch_init(comb_notch_t *filter, int period, double q);

/* Back to silence, ready for a new sentence. */
void comb_notch_reset(comb_notch_t *filter);

/* Filters count samples of audio in place. */
void comb_notch_run(comb_notch_t *filter, float *audio, size_t count);

void comb_notch_free(comb_notch_t *filter);
