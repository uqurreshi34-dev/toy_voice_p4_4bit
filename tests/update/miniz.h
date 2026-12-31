// The chip's own unpacker (tinfl, in its ROM), played by zlib.
#pragma once
#include <stdint.h>
#include <string.h>
#include <zlib.h>
typedef struct { z_stream z; int begun; } tinfl_decompressor;
typedef enum { TINFL_STATUS_FAILED = -1, TINFL_STATUS_DONE = 0, TINFL_STATUS_NEEDS_MORE_INPUT = 1 } tinfl_status;
#define TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF 4
#define TINFL_FLAG_HAS_MORE_INPUT 2
#define tinfl_init(t) memset(t, 0, sizeof *(t))
static inline tinfl_status tinfl_decompress(tinfl_decompressor *t, const uint8_t *in, size_t *in_size, uint8_t *start, uint8_t *out, size_t *out_size, int flags)
{
    (void)start, (void)flags;
    if (!t->begun++ && inflateInit2(&t->z, -15) != Z_OK) return TINFL_STATUS_FAILED;
    t->z.next_in = (uint8_t *)in, t->z.avail_in = *in_size, t->z.next_out = out, t->z.avail_out = *out_size;
    const int how = inflate(&t->z, Z_SYNC_FLUSH);
    *in_size -= t->z.avail_in, *out_size -= t->z.avail_out;
    const int more = (how == Z_OK || how == Z_BUF_ERROR) && t->z.avail_out;
    if (!more) inflateEnd(&t->z);
    return how == Z_STREAM_END ? TINFL_STATUS_DONE : more ? TINFL_STATUS_NEEDS_MORE_INPUT : TINFL_STATUS_FAILED;
}
