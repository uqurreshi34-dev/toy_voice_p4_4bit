// Who this toy is: the name and password of its own Wi-Fi, the same for ever, as on the sticker with the square code.
// Written once, when the toy is made, by tools/make_sticker.py. A new program or an update never touches it.
#pragma once
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>

#define LABEL_MAGIC 0x314c554au  // "JUL1"

typedef struct {
    uint32_t magic;
    char name[32], password[64];  // each ends with a 0
    uint32_t crc;                 // CRC-32 of everything before it
} Label;
_Static_assert(sizeof(Label) == 104, "tools/make_sticker.py writes these bytes");

bool label_read(Label *label);  // false: this toy has no sticker yet
