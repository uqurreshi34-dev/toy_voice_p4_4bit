#include "comb_notch.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

esp_err_t comb_notch_init(comb_notch_t *filter, int period, double q)
{
    if (filter == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    memset(filter, 0, sizeof(*filter));

    if (q <= 0.0 || period < 2) {
        return ESP_OK;  /* pass-through */
    }

    /* As scipy.signal.iircomb(ftype="notch") and jenny_text.comb_coefficients. */
    const double beta = tan(M_PI / (2.0 * q));
    filter->b0 = 1.0 / (1.0 + beta);
    filter->alpha = (1.0 - beta) / (1.0 + beta);

    filter->last_in = calloc((size_t)period, sizeof(double));
    filter->last_out = calloc((size_t)period, sizeof(double));

    if (filter->last_in == NULL || filter->last_out == NULL) {
        comb_notch_free(filter);
        return ESP_ERR_NO_MEM;
    }

    filter->period = period;
    return ESP_OK;
}

void comb_notch_reset(comb_notch_t *filter)
{
    if (filter == NULL || filter->period == 0) {
        return;
    }

    memset(filter->last_in, 0, (size_t)filter->period * sizeof(double));
    memset(filter->last_out, 0, (size_t)filter->period * sizeof(double));
    filter->phase = 0;
}

void comb_notch_run(comb_notch_t *filter, float *audio, size_t count)
{
    if (filter == NULL || audio == NULL || filter->period == 0) {
        return;
    }

    const double b0 = filter->b0;
    const double alpha = filter->alpha;
    double *last_in = filter->last_in;
    double *last_out = filter->last_out;
    int phase = filter->phase;

    for (size_t n = 0; n < count; n++) {
        const double x = (double)audio[n];
        const double y = b0 * (x - last_in[phase]) + alpha * last_out[phase];

        last_in[phase] = x;
        last_out[phase] = y;
        audio[n] = (float)y;

        if (++phase == filter->period) {
            phase = 0;
        }
    }

    filter->phase = phase;
}

void comb_notch_free(comb_notch_t *filter)
{
    if (filter == NULL) {
        return;
    }

    free(filter->last_in);
    free(filter->last_out);
    memset(filter, 0, sizeof(*filter));
}
