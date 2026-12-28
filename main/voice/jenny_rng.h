// NumPy's default random generator, np.random.default_rng(seed), rebuilt in C so the chip rolls the
// same "dice" as JARVIS on the PC: SeedSequence -> PCG64 -> Generator.standard_normal().
#pragma once

#include <stdint.h>

typedef struct {
    uint64_t state_hi, state_lo;  // 128-bit LCG state
    uint64_t inc_hi, inc_lo;      // 128-bit odd increment
} jenny_rng_t;

// The same stream as np.random.default_rng(seed) for a non-negative integer seed.
void jenny_rng_seed(jenny_rng_t *rng, uint64_t seed);

// The next 64 random bits (PCG64, XSL-RR output), as bit_generator.random_raw().
uint64_t jenny_rng_next64(jenny_rng_t *rng);

// The next value of Generator.standard_normal() (float64, NumPy's ziggurat).
double jenny_rng_standard_normal(jenny_rng_t *rng);
