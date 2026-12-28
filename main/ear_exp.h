// e to the x, quickly. The C library's expf takes over a hundred cycles on the P4 (checks, divisions, calls), and the
// ear needs it over a million times a sentence. This one is a short sum the compiler can fold into the loop, within
// 3 units of the last digit of the library's answer (checked over the whole range on a PC).
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>

static inline float ear_exp(float x)
{
    if (x < -87.0f) return 0.0f;  // under the smallest ordinary float
    if (x > 88.0f) x = 88.0f;
    const int32_t n = (int32_t)lroundf(x * 1.44269504f);  // x = n * ln 2 + r, r within +-0.35
    const float r = (x - (float)n * 0.693145752f) - (float)n * 1.42860677e-6f;
    const float sum = 1.0f + r * (1.0f + r * (0.5f + r * (0.166666667f + r * (0.0416666667f + r * (0.00833333333f + r * 0.00138888889f)))));
    int32_t bits;
    memcpy(&bits, &sum, sizeof bits);
    bits += n * (1 << 23);
    float y;
    memcpy(&y, &bits, sizeof y);
    return y;
}
