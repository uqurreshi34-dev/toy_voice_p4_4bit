// The toy's knowledge lies in its own part of the flash, packed small, apart from the program: the ear's tables,
// the brain's pack, her voice and the sounds of words. At start-up each is unpacked into PSRAM and checked. Another pack can be put there without
// touching the program (made by tools/make_packs.py).
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "esp_partition.h"

// Unpacks the pack called name into to, which has room for size bytes. NULL when it is there whole, otherwise what is
// wrong. *got: its real size. to NULL: only its size is looked up.
const char *packs_load(const char *name, void *to, size_t size, size_t *got);

// Only the first size bytes of a pack that is longer than that. They are not checked: load the pack for that.
const char *packs_peek(const char *name, void *to, size_t size);

// The same for one squeezed piece anywhere in the flash: from at, packed bytes long, size bytes when unpacked.
const char *packs_unpack(const esp_partition_t *flash, size_t at, size_t packed, size_t size, uint32_t crc, uint8_t *to);
