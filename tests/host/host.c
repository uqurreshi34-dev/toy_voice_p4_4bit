// The toy's ear on a PC: the very C files of main/, with the board's vector maths written out in plain C.
//   ear words clip.raw ...      what it hears, a line for each clip (16 kHz, 16-bit)
//   ear bands clip.raw out.bin  what it reads from a clip: [EAR_BANDS][frames] floats
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ear_features.h"
#include "ear_listen.h"
#include "esp32_p4_conv1d_ncl_simd.h"
#include "esp32_p4_pie_common.h"
#include "room.h"
#include "two_cores.h"

unsigned char ear_tables[EAR_TABLES_SIZE] asm("ear_weights_bin") __attribute__((aligned(128)));
void two_cores_run(two_cores_fn fn, void *arg) { fn(arg, 1); fn(arg, 0); }
void *room_take(RoomTenant who, size_t bytes) { return aligned_alloc(128, (bytes + 127) / 128 * 128); }
void *room_take_fast(RoomTenant who, size_t bytes) { return room_take(who, bytes); }

int32_t pie_sum_s8_aligned16(const int8_t *x, int c16)
{
    int32_t s = 0;
    for (int i = 0; i < c16 * 16; ++i) s += x[i];
    return s;
}
void pie_gemm_mblk16_s8_vsmulas(const int8_t *a, const int8_t *b, int32_t k16, int32_t m, int32_t *acc, int32_t stride)
{
    if (((uintptr_t)a | (uintptr_t)b | (uintptr_t)acc) & 15) { puts("UNALIGNED"); exit(1); }  // the board would go wrong here
    for (int r = 0; r < m; ++r)
        for (int j = 0; j < 16; ++j) {
            int32_t s = 0;
            for (int k = 0; k < k16 * 16; ++k) s += a[r * k16 * 16 + k] * b[k * 16 + j];
            acc[r * (stride / 4) + j] = s;
        }
}
// Layers ear_int8.c does not take would come here. The ear has none.
int conv1d_ncl_s8_fscale_simd(const int8_t *i, const int8_t *f, const int32_t *b, int8_t *o, int B, int C, int L, int OC, int K, int S, int pl, int pr, int D,
                              bool oiw, int32_t iz, int32_t fz, const float *sc, int32_t oz, void *x, size_t xb, void *y, size_t yb, void *z, size_t zb, int32_t mn, int32_t mx)
{ puts("A LAYER WENT PAST ear_int8.c"); exit(1); }
int conv1d_ncl_s8_flut_simd(const int8_t *i, const int8_t *f, const int32_t *b, int8_t *o, int B, int C, int L, int OC, int K, int S, int pl, int pr, int D,
                            bool oiw, int32_t iz, int32_t fz, const float *sc, const int8_t *lut, int32_t oz, void *x, size_t xb, void *y, size_t yb, void *z, size_t zb, int32_t mn, int32_t mx)
{ puts("A LAYER WENT PAST ear_int8.c"); exit(1); }

static int16_t sound[EAR_SAMPLE_RATE * 70];
static int load(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) { printf("cannot open %s\n", path); exit(1); }
    const int n = (int)fread(sound, 2, sizeof sound / 2, f);
    fclose(f);
    return n;
}

int main(int count, char **args)
{
    if (count < 3) return 2;
    if (!strcmp(args[1], "bands")) {
        const int n = load(args[2]), frames = ear_feature_frames(n);
        float *out = calloc((size_t)EAR_BANDS * frames, sizeof *out);
        ear_features(sound, n, out, frames);
        FILE *f = fopen(args[3], "wb");
        fwrite(out, sizeof *out, (size_t)EAR_BANDS * frames, f);
        return fclose(f);
    }
    FILE *f = fopen(EAR_TABLES_FILE, "rb");
    if (!f || fread(ear_tables, 1, sizeof ear_tables, f) != sizeof ear_tables || ear_listen_init()) { puts("the ear did not start"); return 1; }
    for (int i = 2; i < count; ++i) {
        char text[4096];
        EarTimes times;
        ear_listen_new();
        puts(ear_listen(sound, load(args[i]), text, sizeof text, 0, &times, NULL) ? "FAILED" : text);
    }
    return 0;
}
