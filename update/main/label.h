// Who this toy is: its name, and what it needs to check that a phone knows the secret on its sticker. The secret itself is
// not in the toy, so nobody can read it out of one (SRP, RFC 5054: salt and verifier).
// Written once, when the toy is made, by tools/make_sticker.py. A new program or an update never touches it.
#pragma once
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>

#define LABEL_MAGIC 0x324c554au  // "JUL2"

typedef struct {
    uint32_t magic;
    char name[32];  // ends with a 0
    uint8_t salt[16], verifier[384];
    uint32_t crc;   // CRC-32 of everything before it
} Label;
_Static_assert(sizeof(Label) == 440, "tools/make_sticker.py writes these bytes");

bool label_read(Label *label);  // false: this toy has no sticker yet
