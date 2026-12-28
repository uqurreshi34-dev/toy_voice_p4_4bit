// NumPy's default_rng() in C. Follows NumPy 2.5.3 (BSD-3-Clause): bit_generator.pyx (SeedSequence),
// src/pcg64/pcg64.h (PCG64 XSL-RR, 128-bit) and src/distributions/distributions.c
// (random_standard_normal). The ESP32-P4 has no 128-bit integers, so the 128-bit multiply is done
// in 64-bit halves. tools/test_jenny_rng.py checks the output against numpy itself.
#include "jenny_rng.h"

#include <math.h>
#include "jenny_ziggurat.h"

// ---- SeedSequence (pool size 4) --------------------------------------------------------------------

#define POOL 4
#define INIT_A 0x43b0d7e5u
#define MULT_A 0x931e8875u
#define INIT_B 0x8b51f9ddu
#define MULT_B 0x58f38dedu
#define MIX_MULT_L 0xca01f9ddu
#define MIX_MULT_R 0x4973f715u
#define XSHIFT 16

static uint32_t hashmix(uint32_t value, uint32_t *hash_const)
{
    value ^= *hash_const;
    *hash_const *= MULT_A;
    value *= *hash_const;
    value ^= value >> XSHIFT;
    return value;
}

static uint32_t mix(uint32_t x, uint32_t y)
{
    uint32_t result = MIX_MULT_L * x - MIX_MULT_R * y;
    result ^= result >> XSHIFT;
    return result;
}

// SeedSequence(seed).generate_state(4, np.uint64) for a non-negative integer seed.
static void seed_sequence_state(uint64_t seed, uint64_t out[4])
{
    // _coerce_to_uint32_array: 32-bit words, lowest first, as many as the number needs (at least one).
    uint32_t entropy[2];
    int n_entropy = 0;
    do {
        entropy[n_entropy++] = (uint32_t)seed;
        seed >>= 32;
    } while (seed != 0);

    uint32_t pool[POOL];
    uint32_t hash_const = INIT_A;
    for (int i = 0; i < POOL; i++)
        pool[i] = hashmix(i < n_entropy ? entropy[i] : 0, &hash_const);
    for (int src = 0; src < POOL; src++)
        for (int dst = 0; dst < POOL; dst++)
            if (src != dst)
                pool[dst] = mix(pool[dst], hashmix(pool[src], &hash_const));
    // (No entropy words beyond the pool size: a 64-bit seed is at most 2 words.)

    uint32_t words[8];
    uint32_t hash_b = INIT_B;
    for (int i = 0; i < 8; i++) {
        uint32_t value = pool[i % POOL];
        value ^= hash_b;
        hash_b *= MULT_B;
        value *= hash_b;
        value ^= value >> XSHIFT;
        words[i] = value;
    }
    for (int i = 0; i < 4; i++)
        out[i] = (uint64_t)words[2 * i] | ((uint64_t)words[2 * i + 1] << 32);  // little-endian pairs
}

// ---- PCG64 -------------------------------------------------------------------------------------------

#define MULT_HI 2549297995355413924ULL
#define MULT_LO 4865540595714422341ULL

static void mul_64x64(uint64_t a, uint64_t b, uint64_t *hi, uint64_t *lo)
{
    const uint64_t a0 = (uint32_t)a, a1 = a >> 32, b0 = (uint32_t)b, b1 = b >> 32;
    const uint64_t p00 = a0 * b0, p01 = a0 * b1, p10 = a1 * b0, p11 = a1 * b1;
    const uint64_t mid = (p00 >> 32) + (uint32_t)p01 + (uint32_t)p10;
    *lo = (mid << 32) | (uint32_t)p00;
    *hi = p11 + (p01 >> 32) + (p10 >> 32) + (mid >> 32);
}

// state = state * MULT + inc (mod 2^128)
static void step(jenny_rng_t *rng)
{
    uint64_t hi, lo;
    mul_64x64(rng->state_lo, MULT_LO, &hi, &lo);
    hi += rng->state_hi * MULT_LO + rng->state_lo * MULT_HI;
    const uint64_t new_lo = lo + rng->inc_lo;
    rng->state_hi = hi + rng->inc_hi + (new_lo < lo);
    rng->state_lo = new_lo;
}

void jenny_rng_seed(jenny_rng_t *rng, uint64_t seed)
{
    uint64_t s[4];
    seed_sequence_state(seed, s);

    // pcg64_set_seed(seed = s[0..1], inc = s[2..3]); pcg_setseq_128_srandom_r(initstate, initseq).
    rng->inc_hi = (s[2] << 1) | (s[3] >> 63);
    rng->inc_lo = (s[3] << 1) | 1u;
    rng->state_hi = 0;
    rng->state_lo = 0;
    step(rng);
    const uint64_t lo = rng->state_lo + s[1];
    rng->state_hi += s[0] + (lo < rng->state_lo);
    rng->state_lo = lo;
    step(rng);
}

uint64_t jenny_rng_next64(jenny_rng_t *rng)
{
    step(rng);
    const uint64_t value = rng->state_hi ^ rng->state_lo;
    const unsigned rot = (unsigned)(rng->state_hi >> 58);
    return (value >> rot) | (value << ((64 - rot) & 63));
}

static double next_double(jenny_rng_t *rng)
{
    return (double)(jenny_rng_next64(rng) >> 11) * (1.0 / 9007199254740992.0);
}

double jenny_rng_standard_normal(jenny_rng_t *rng)
{
    for (;;) {
        uint64_t r = jenny_rng_next64(rng);
        const int idx = (int)(r & 0xff);
        r >>= 8;
        const int sign = (int)(r & 0x1);
        const uint64_t rabs = (r >> 1) & 0x000fffffffffffffULL;
        double x = (double)rabs * wi_double[idx];
        if (sign)
            x = -x;
        if (rabs < ki_double[idx])
            return x;  // 99.3% of the time
        if (idx == 0) {
            for (;;) {
                const double xx = -ziggurat_nor_inv_r * log1p(-next_double(rng));
                const double yy = -log1p(-next_double(rng));
                if (yy + yy > xx * xx)
                    return ((rabs >> 8) & 0x1) ? -(ziggurat_nor_r + xx) : ziggurat_nor_r + xx;
            }
        } else if ((fi_double[idx - 1] - fi_double[idx]) * next_double(rng) + fi_double[idx] <
                   exp(-0.5 * x * x)) {
            return x;
        }
    }
}
