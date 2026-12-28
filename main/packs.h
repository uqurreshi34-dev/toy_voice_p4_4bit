// The toy's knowledge lies in its own part of the flash, packed small, apart from the program: the ear's tables,
// the brain's pack, her voice and the sounds of words. At start-up each is unpacked into PSRAM and checked. Another pack can be put there without
// touching the program (made by tools/make_packs.py).
#pragma once
#include <stddef.h>

// Unpacks the pack called name into to, which has room for size bytes. NULL when it is there whole, otherwise what is
// wrong. *got: its real size. to NULL: only its size is looked up.
const char *packs_load(const char *name, void *to, size_t size, size_t *got);
