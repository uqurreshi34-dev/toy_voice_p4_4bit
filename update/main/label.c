#include "label.h"
#include <stddef.h>
#include <string.h>
#include "esp_partition.h"
#include "esp_rom_crc.h"

#define NAME_MOST 29  // the longest name that a Bluetooth advert can carry

bool label_read(Label *label)
{
    const esp_partition_t *flash = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "label");
    if (!flash || esp_partition_read(flash, 0, label, sizeof *label) != ESP_OK) return false;
    const size_t name = strnlen(label->name, sizeof label->name);
    return label->magic == LABEL_MAGIC && name >= 1 && name <= NAME_MOST
        && label->crc == esp_rom_crc32_le(0, (const uint8_t *)label, offsetof(Label, crc));
}
