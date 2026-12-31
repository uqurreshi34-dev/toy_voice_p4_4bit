// New words for the toy: stories, jokes, facts and riddles that came after it was made.
//
// The brain's pack is her words followed by what was trained (its vocabulary, model and weights). An update is only the words,
// squeezed and signed by us; the trained part stays the toy's own. Two places in the flash hold updates by turns, so the last good one is never written over,
// and what the toy was made with stays in the packs partition for ever.
// Shared by the toy and by its update mode (update/). Made by tools/make_update.py.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "brain.h"
#include "esp_partition.h"

#define WORDS_MAGIC 0x3150554au  // "JUP1"
#define WORDS_SLOTS 2
#define WORDS_SIZE_MOST (1024 * 1024)  // unpacked
#define WORDS_FIRST 256          // a slot: its head, then from here the squeezed words. The head is written last

typedef struct {                 // the first bytes of an update file; everything before signature is signed
    uint32_t magic, number;      // each update has a higher number than the one before
    uint32_t packed, size, crc;  // the words: squeezed, unpacked, and the CRC-32 of the unpacked ones
    uint32_t trained;            // the CRC-32 of the trained part they belong to
    uint8_t sha256[32];          // of the squeezed words
    uint8_t signature[64];       // ECDSA P-256 with SHA-256: r, s
} Words;
_Static_assert(sizeof(Words) == 120, "tools/make_update.py writes these bytes");
#define WORDS_SIGNED offsetof(Words, signature)

const esp_partition_t *words_slot(int slot);       // NULL: this toy has no room for updates
size_t words_room(void);                           // the most squeezed words a slot holds
bool words_head(int slot, Words *head);            // false: nothing whole is in there
int words_newest(Words *head);                     // the slot of the newest update, or -1
esp_err_t words_commit(int slot, const Words *head);  // the last thing written: from now on the slot counts

// Opens the brain with the newest words that are good, or with what the toy was made with. NULL: ready. *number: the update in
// use, 0 for none. only: nothing but this slot, with this head (an update that is not committed yet), or -1.
const char *words_open(brain_t *brain, const brain_host_t *host, uint32_t *number, int only, const Words *head);
