// The packs on the toy: dinosaurs, cats ... Each has its own place on the shelf, one block of the flash, so a pack comes
// or goes without touching the others. One place always stays empty: a new pack is written there and checked before the
// old one of the same topic goes, so a loss of power at any moment leaves her with one or the other, whole.
// Shared by the toy and by its update mode (update/). Packs are made by tools/make_topic.py.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

#define SHELF_MAGIC 0x314b504au      // "JPK1"
#define SHELF_BLOCK 4096
#define SHELF_MOST 24                // places, the empty one too
#define SHELF_FIRST 256              // a place: its head, then from here the squeezed pack. The head is written last
#define SHELF_PACKED_MOST (SHELF_BLOCK - SHELF_FIRST)
#define SHELF_SIZE_MOST (64 * 1024)  // unpacked

typedef struct {                     // the first bytes of a pack file; everything before signature is signed
    uint32_t magic;
    char topic[16];                  // ends with a 0
    uint16_t number, revision;       // Dinosaurs 1, 2 ...; the same one made again has a higher revision
    uint32_t packed, size, crc;      // squeezed, unpacked, and the CRC-32 of the unpacked pack
    uint8_t sha256[32];              // of the squeezed pack
    uint8_t signature[64];           // ECDSA P-256 with SHA-256: r, s
} Pack;
_Static_assert(sizeof(Pack) == 132, "tools/make_topic.py writes these bytes");
#define PACK_SIGNED offsetof(Pack, signature)

typedef struct { Pack head; uint32_t order; int place; } Placed;  // order: the one that came last has the highest

int shelf_list(Placed *list);                          // what is on it, at most SHELF_MOST - 1. Needs room for SHELF_MOST
int shelf_room(int count);                             // how many more topics fit next to these
const char *shelf_open(const Placed *pack, char *to);  // unpacks it into to (head.size bytes) and checks it. NULL: good
// Puts a pack there, in place of another of the same topic. NULL when it is in, otherwise why not, for a parent to read.
const char *shelf_put(const Pack *head, const uint8_t *packed);
esp_err_t shelf_remove(const char *topic);
