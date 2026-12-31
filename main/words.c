#include "words.h"
#include <stdio.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "esp_rom_crc.h"
#include "packs.h"

#define PACK_TRAINED 17  // the first trained part of a brain pack, S_VOCAB in brain.c; all that follow are trained too

typedef struct { Words head; uint32_t crc; } Kept;  // crc: a head that was cut short by a loss of power does not count

const esp_partition_t *words_slot(int slot)
{
    static const char *const NAMES[WORDS_SLOTS] = {"words_a", "words_b"};
    return esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, NAMES[slot]);
}

size_t words_room(void)
{
    const esp_partition_t *flash = words_slot(0);
    return flash ? flash->size - WORDS_FIRST : 0;
}

bool words_head(int slot, Words *head)
{
    Kept kept;
    const esp_partition_t *flash = words_slot(slot);
    if (!flash || esp_partition_read(flash, 0, &kept, sizeof kept) != ESP_OK) return false;
    if (kept.head.magic != WORDS_MAGIC || kept.crc != esp_rom_crc32_le(0, (const uint8_t *)&kept.head, sizeof kept.head)) return false;
    *head = kept.head;
    return true;
}

int words_newest(Words *head)
{
    int newest = -1;
    for (int slot = 0; slot < WORDS_SLOTS; ++slot) {
        Words one;
        if (!words_head(slot, &one) || (newest >= 0 && one.number <= head->number)) continue;
        newest = slot;
        *head = one;
    }
    return newest;
}

esp_err_t words_commit(int slot, const Words *head)
{
    const Kept kept = {*head, esp_rom_crc32_le(0, (const uint8_t *)head, sizeof *head)};
    return esp_partition_write(words_slot(slot), 0, &kept, sizeof kept);
}

// The toy's own pack is in pack: puts these words in front of the same trained part and opens the brain.
static const char *with_words(brain_t *brain, uint8_t *pack, size_t own_words, size_t trained, int slot, const Words *w, const brain_host_t *host)
{
    if (esp_rom_crc32_le(0, pack + own_words, trained) != w->trained) return "the words are for another toy";
    memmove(pack + w->size, pack + own_words, trained);
    const char *wrong = packs_unpack(words_slot(slot), WORDS_FIRST, w->packed, w->size, w->crc, pack);
    return wrong ? wrong : brain_open(brain, pack, w->size + trained, host);
}

static bool fits(const Words *w) { return w->packed <= words_room() && w->size <= WORDS_SIZE_MOST && w->size % 4 == 0; }

const char *words_open(brain_t *brain, const brain_host_t *host, uint32_t *number, int only, const Words *head)
{
    Words found[WORDS_SLOTS];
    int slots[WORDS_SLOTS], count = 0;  // the newest first
    if (only >= 0) {
        if (!fits(head)) return "the words are too big";
        found[count] = *head;
        slots[count++] = only;
    } else {
        const int newest = words_newest(&found[0]);
        if (newest >= 0) slots[count++] = newest;
        for (int slot = 0; count && slot < WORDS_SLOTS; ++slot) if (slot != newest && words_head(slot, &found[count])) slots[count++] = slot;
    }

    size_t size = 0, more = 0;
    uint32_t start[4 + 2 * (PACK_TRAINED + 1)];
    const char *wrong = packs_load("brain", NULL, 0, &size);
    if (!wrong) wrong = packs_peek("brain", start, sizeof start);
    if (wrong) return wrong;
    const uint32_t own = start[4 + 2 * PACK_TRAINED];  // how long the words are that she was made with
    for (int i = 0; i < count; ++i) if (fits(&found[i]) && found[i].size > own + more) more = found[i].size - own;
    // One piece of memory for all tries: two would leave a hole that the rest of the toy cannot use.
    uint8_t *pack = heap_caps_aligned_alloc(16, size + more, MALLOC_CAP_SPIRAM);
    if (!pack) return "no memory for the brain";
    for (int i = 0; i < count; ++i) {
        if (!fits(&found[i])) continue;
        wrong = packs_load("brain", pack, size, &size);
        if (!wrong) wrong = brain_open(brain, pack, size, host);
        if (wrong) break;  // from here on own is known to be right too
        wrong = with_words(brain, pack, own, size - own, slots[i], &found[i], host);
        if (!wrong) { *number = found[i].number; return NULL; }
        printf("[words] update %u is left out: %s\n", (unsigned)found[i].number, wrong);
    }
    if (only >= 0) {
        heap_caps_free(pack);
        return wrong;
    }
    *number = 0;
    wrong = packs_load("brain", pack, size, &size);
    return wrong ? wrong : brain_open(brain, pack, size, host);
}
