#include "packs.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "esp_rom_crc.h"
#include "miniz.h"

#define PARTITION "packs"
#define MAGIC 0x314b4350u  // "PCK1"
#define MOST 16
#define CHUNK 32768

typedef struct { char name[16]; uint32_t at, packed, size, crc; } Entry;
typedef struct { uint32_t magic, count, crc; Entry entry[MOST]; } Contents;  // crc: of the entries
typedef struct { tinfl_decompressor unpacker; uint8_t in[CHUNK]; } Work;

static const char *unpack(const esp_partition_t *flash, size_t at, size_t packed, size_t size, const uint32_t *crc, uint8_t *to)  // crc NULL: only the beginning
{
    Work *work = malloc(sizeof *work);
    if (!work) return "no memory to unpack with";
    const char *wrong = "a pack is damaged";
    size_t read = 0, have = 0, used = 0, out = 0;
    tinfl_init(&work->unpacker);
    for (;;) {
        if (used == have) {
            used = 0;
            have = packed - read < CHUNK ? packed - read : CHUNK;
            if (have && esp_partition_read(flash, at + read, work->in, have) != ESP_OK) {
                wrong = "a pack could not be read";
                break;
            }
            read += have;
        }
        size_t in = have - used, room = size - out;
        const tinfl_status how = tinfl_decompress(&work->unpacker, work->in + used, &in, to, to + out, &room,
            TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF | (read < packed ? TINFL_FLAG_HAS_MORE_INPUT : 0));
        used += in;
        out += room;
        if (how == TINFL_STATUS_DONE) {
            if (out == size && crc && esp_rom_crc32_le(0, to, out) == *crc) wrong = NULL;
            break;
        }
        if (!crc && out == size) {
            wrong = NULL;
            break;
        }
        if (how != TINFL_STATUS_NEEDS_MORE_INPUT || read >= packed) break;
    }
    free(work);
    return wrong;
}

const char *packs_unpack(const esp_partition_t *flash, size_t at, size_t packed, size_t size, uint32_t crc, uint8_t *to)
{
    return unpack(flash, at, packed, size, &crc, to);
}

// The entry called name in the list of packs. NULL when it is found, otherwise what is wrong.
static const char *find(const char *name, const esp_partition_t **flash, Entry *entry)
{
    *flash = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, PARTITION);
    if (!*flash) return "there is no packs partition";
    Contents all;
    if (esp_partition_read(*flash, 0, &all, sizeof all) != ESP_OK) return "the flash could not be read";
    if (all.magic != MAGIC || all.count > MOST) return "there are no packs in the flash";
    if (esp_rom_crc32_le(0, (const uint8_t *)all.entry, sizeof all.entry) != all.crc) return "the list of packs is damaged";
    for (uint32_t i = 0; i < all.count; ++i) {
        const Entry *e = &all.entry[i];
        if (strncmp(e->name, name, sizeof e->name)) continue;
        if (e->at > (*flash)->size || e->packed > (*flash)->size - e->at) return "the list of packs is damaged";
        *entry = *e;
        return NULL;
    }
    return "a pack is missing";
}

const char *packs_load(const char *name, void *to, size_t size, size_t *got)
{
    const esp_partition_t *flash;
    Entry e;
    const char *wrong = find(name, &flash, &e);
    if (wrong) return wrong;
    if (to && e.size > size) return "a pack is too big for its place";
    if (to) wrong = unpack(flash, e.at, e.packed, e.size, &e.crc, to);
    if (!wrong) *got = e.size;
    return wrong;
}

const char *packs_peek(const char *name, void *to, size_t size)
{
    const esp_partition_t *flash;
    Entry e;
    const char *wrong = find(name, &flash, &e);
    if (wrong) return wrong;
    return e.size <= size ? "a pack is too small" : unpack(flash, e.at, e.packed, size, NULL, to);
}
