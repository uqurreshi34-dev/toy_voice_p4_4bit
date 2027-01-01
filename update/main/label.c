#include "label.h"
#include <stddef.h>
#include <string.h>
#include "esp_partition.h"
#include "esp_rom_crc.h"

#define PASSWORD_LEAST 8  // WPA2 takes nothing shorter

static bool is_text(const char *text, size_t room, size_t least)
{
    const size_t length = strnlen(text, room);
    return length >= least && length < room;
}

bool label_read(Label *label)
{
    const esp_partition_t *flash = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "label");
    return flash && esp_partition_read(flash, 0, label, sizeof *label) == ESP_OK
        && label->magic == LABEL_MAGIC && label->crc == esp_rom_crc32_le(0, (const uint8_t *)label, offsetof(Label, crc))
        && is_text(label->name, sizeof label->name, 1) && is_text(label->password, sizeof label->password, PASSWORD_LEAST);
}
