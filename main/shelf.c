#include "shelf.h"
#include <string.h>
#include "esp_heap_caps.h"
#include "esp_partition.h"
#include "esp_rom_crc.h"
#include "packs.h"
#include "topic.h"

typedef struct { Pack head; uint32_t order, crc; } Kept;  // crc: a head that was cut short by a loss of power does not count

static const esp_partition_t *shelf(void)
{
    return esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "shelf");
}

static int places(const esp_partition_t *flash)
{
    const int count = flash ? (int)(flash->size / SHELF_BLOCK) : 0;
    return count < SHELF_MOST ? count : SHELF_MOST;
}

static bool look(const esp_partition_t *flash, int place, Placed *found)
{
    Kept kept;
    if (esp_partition_read(flash, place * SHELF_BLOCK, &kept, sizeof kept) != ESP_OK || kept.head.magic != SHELF_MAGIC
        || kept.crc != esp_rom_crc32_le(0, (const uint8_t *)&kept, offsetof(Kept, crc)) || kept.head.packed > SHELF_PACKED_MOST
        || !kept.head.size || kept.head.size > SHELF_SIZE_MOST || !memchr(kept.head.topic, 0, sizeof kept.head.topic)) return false;
    *found = (Placed){kept.head, kept.order, place};
    return true;
}

static int find(const Placed *list, int count, const char *topic)
{
    for (int i = 0; i < count; ++i) if (!strcmp(list[i].head.topic, topic)) return i;
    return -1;
}

int shelf_list(Placed *list)
{
    const esp_partition_t *flash = shelf();
    int count = 0;
    for (int place = 0; place < places(flash); ++place) {
        Placed one;
        if (!look(flash, place, &one)) continue;
        const int twin = find(list, count, one.head.topic);  // only after a loss of power between the new one and the old
        if (twin < 0) list[count++] = one;
        else if (one.order > list[twin].order) list[twin] = one;
    }
    return count;
}

int shelf_room(int count)
{
    const int room = places(shelf()) - 1 - count;
    return room > 0 ? room : 0;
}

const char *shelf_open(const Placed *pack, char *to)
{
    const char *wrong = packs_unpack(shelf(), pack->place * SHELF_BLOCK + SHELF_FIRST, pack->head.packed, pack->head.size, pack->head.crc, (uint8_t *)to);
    return wrong ? wrong : topic_good(to, pack->head.size) ? NULL : "the pack cannot be read";
}

static esp_err_t clear(const esp_partition_t *flash, const char *topic, int but)  // every place with this topic, apart from but
{
    esp_err_t err = ESP_OK;
    for (int place = 0; place < places(flash); ++place) {
        Placed one;
        if (place == but || !look(flash, place, &one) || strcmp(one.head.topic, topic)) continue;
        const esp_err_t now = esp_partition_erase_range(flash, place * SHELF_BLOCK, SHELF_BLOCK);
        if (now != ESP_OK) err = now;
    }
    return err;
}

esp_err_t shelf_remove(const char *topic) { return clear(shelf(), topic, -1); }

// Writes it into an empty place and tries it out there, before it counts.
static bool write_down(const esp_partition_t *flash, int place, const Kept *kept, const uint8_t *packed)
{
    const size_t at = place * SHELF_BLOCK;
    const Placed there = {kept->head, kept->order, place};
    Placed back;
    char *text = heap_caps_malloc(kept->head.size, MALLOC_CAP_SPIRAM);
    const bool good = text && esp_partition_erase_range(flash, at, SHELF_BLOCK) == ESP_OK
        && esp_partition_write(flash, at + SHELF_FIRST, packed, kept->head.packed) == ESP_OK && !shelf_open(&there, text)
        && esp_partition_write(flash, at, kept, sizeof *kept) == ESP_OK && look(flash, place, &back) && !memcmp(&back.head, &kept->head, sizeof back.head);
    heap_caps_free(text);
    return good;
}

const char *shelf_put(const Pack *head, const uint8_t *packed)
{
    static Placed list[SHELF_MOST];
    const esp_partition_t *flash = shelf();
    if (head->packed > SHELF_PACKED_MOST || !head->size || head->size > SHELF_SIZE_MOST) return "This pack is too big for her.";
    const int count = shelf_list(list), old = find(list, count, head->topic);
    if (old >= 0 && list[old].head.number == head->number) {
        if (list[old].head.revision == head->revision) return NULL;  // she has it already
        if (list[old].head.revision > head->revision) return "She already has a newer copy of this pack.";
    }
    if (old < 0 && !shelf_room(count)) return "She has no room for another pack. Please take one off first.";

    bool taken[SHELF_MOST] = {false};
    Kept kept = {.head = *head, .order = 1};
    int after = 0;  // the places are used by turns, so that none wears out before the others
    for (int i = 0; i < count; ++i) {
        taken[list[i].place] = true;
        if (list[i].order < kept.order) continue;
        kept.order = list[i].order + 1;
        after = list[i].place + 1;
    }
    kept.crc = esp_rom_crc32_le(0, (const uint8_t *)&kept, offsetof(Kept, crc));
    for (int i = 0, all = places(flash); i < all; ++i) {
        const int place = (after + i) % all;
        if (taken[place]) continue;
        if (!write_down(flash, place, &kept, packed)) break;
        clear(flash, head->topic, place);
        return NULL;
    }
    return "She could not write it down. Please try again.";
}
