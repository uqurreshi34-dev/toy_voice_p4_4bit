// The cousin's P4 int8 Conv1D kernel, shared between the ESP32-P4's two cores (see fast_int8.h).
//
// conv1d_ncl_s8_fscale_simd sums whole numbers (exact in any order) and finishes each output
// channel on its own with that channel's scale, so splitting the output channels between the two
// cores gives exactly the same bytes. Core 1 gets its own scratch buffers.
#include <stddef.h>
#include "esp32_p4_conv1d_ncl_simd.h"
#include "fast_int8.h"
#include "two_cores.h"

// The same size as the generated code's p4_scr_* buffers.
#include "room.h"
#define SCRATCH_BYTES ROOM_SCRATCH_BYTES

// Below this many multiply-adds, handing half to core 1 costs more than it saves.
#define TWO_CORE_MIN_MACS 200000


typedef struct {
    const int8_t *i, *f;
    const int32_t *bi;
    int8_t *o;
    int B, C, L, OC, K, S, pL, pR, D;
    bool oiw;
    int32_t iz, fz, oz, mn, mx;
    const float *sc;
    const int8_t *lut;   // not NULL: each output goes through this 256-entry table (flut)
    void *as, *bs, *cs;
    size_t ab, bb, cb;
    int split, out_len;
    int rc[2];
} Job;

static void half(void *arg, int part)
{
    Job *j = (Job *)arg;
    const int k0 = part ? j->split : 0;
    const int k1 = part ? j->OC : j->split;
    const size_t taps = (size_t)j->C * j->K;

    void *as = part ? room_scratch(3) : j->as, *bs = part ? room_scratch(4) : j->bs, *cs = part ? room_scratch(5) : j->cs;
    const size_t ab = part ? SCRATCH_BYTES : j->ab, bb = part ? SCRATCH_BYTES : j->bb;
    const size_t cb = part ? SCRATCH_BYTES : j->cb;
    const int8_t *f = j->f + (size_t)k0 * taps;
    const int32_t *bi = j->bi ? j->bi + k0 : NULL;
    int8_t *o = j->o + (size_t)k0 * j->out_len;
    j->rc[part] = j->lut
        ? conv1d_ncl_s8_flut_simd(j->i, f, bi, o, 1, j->C, j->L, k1 - k0, j->K, j->S, j->pL, j->pR, j->D, true,
                                  j->iz, j->fz, j->sc + k0, j->lut, j->oz, as, ab, bs, bb, cs, cb, j->mn, j->mx)
        : conv1d_ncl_s8_fscale_simd(j->i, f, bi, o, 1, j->C, j->L, k1 - k0, j->K, j->S, j->pL, j->pR, j->D, true,
                                    j->iz, j->fz, j->sc + k0, j->oz, as, ab, bs, bb, cs, cb, j->mn, j->mx);
}

// The whole layer on this core, as the generated code does.
static int whole(const Job *j)
{
    return j->lut
        ? conv1d_ncl_s8_flut_simd(j->i, j->f, j->bi, j->o, j->B, j->C, j->L, j->OC, j->K, j->S, j->pL, j->pR, j->D, j->oiw,
                                  j->iz, j->fz, j->sc, j->lut, j->oz, j->as, j->ab, j->bs, j->bb, j->cs, j->cb, j->mn, j->mx)
        : conv1d_ncl_s8_fscale_simd(j->i, j->f, j->bi, j->o, j->B, j->C, j->L, j->OC, j->K, j->S, j->pL, j->pR, j->D, j->oiw,
                                    j->iz, j->fz, j->sc, j->oz, j->as, j->ab, j->bs, j->bb, j->cs, j->cb, j->mn, j->mx);
}

static int both(Job *j)
{
    const int eff_k = j->D * (j->K - 1) + 1;
    const int num = j->L + j->pL + j->pR - eff_k;
    j->out_len = (num >= 0 && j->S > 0) ? num / j->S + 1 : 0;
    const long macs = (long)j->OC * j->out_len * j->C * j->K;

    // One core when the layout or size does not suit a split (or a scale list is missing).
    if (j->B != 1 || !j->oiw || !j->sc || j->OC <= 16 || j->out_len <= 0 || macs < TWO_CORE_MIN_MACS) return whole(j);

    // Split on a multiple of 16 channels, the kernel's tile width (24 channels: 16 and 8).
    j->split = (j->OC / 2) & ~15;
    if (j->split == 0) j->split = 16;
    two_cores_run(half, j);

    // A half the kernel would not take: do the whole layer on this core.
    return j->rc[0] == 0 && j->rc[1] == 0 ? 0 : whole(j);
}

int conv1d_ncl_s8_fscale_simd_2core(const int8_t *i, const int8_t *f, const int32_t *bi, int8_t *o, int B, int C,
                                    int L, int OC, int K, int S, int pL, int pR, int D, bool oiw, int32_t iz,
                                    int32_t fz, const float *sc, int32_t oz, void *as, size_t ab, void *bs,
                                    size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx)
{
    Job j = {i, f, bi, o, B, C, L, OC, K, S, pL, pR, D, oiw, iz, fz, oz, mn, mx, sc, NULL, as, bs, cs, ab, bb, cb, 0, 0, {0, 0}};
    return both(&j);
}

int conv1d_ncl_s8_flut_simd_2core(const int8_t *i, const int8_t *f, const int32_t *bi, int8_t *o, int B, int C,
                                  int L, int OC, int K, int S, int pL, int pR, int D, bool oiw, int32_t iz,
                                  int32_t fz, const float *sc, const int8_t *lut, int32_t oz, void *as, size_t ab,
                                  void *bs, size_t bb, void *cs, size_t cb, int32_t mn, int32_t mx)
{
    Job j = {i, f, bi, o, B, C, L, OC, K, S, pL, pR, D, oiw, iz, fz, oz, mn, mx, sc, lut, as, bs, cs, ab, bb, cb, 0, 0, {0, 0}};
    return both(&j);
}
