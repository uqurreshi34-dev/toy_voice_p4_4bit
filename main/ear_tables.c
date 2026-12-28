// The ear's tables, unpacked into PSRAM at start-up. ear_weights.h points into them by their fixed address.
#include "ear_tables.h"
#include "esp_attr.h"
#include "packs.h"

EXT_RAM_BSS_ATTR unsigned char ear_tables[EAR_TABLES_SIZE] asm("ear_weights_bin") __attribute__((aligned(128)));

const char *ear_tables_load(void)
{
    size_t got = 0;
    const char *wrong = packs_load("ear", ear_tables, sizeof ear_tables, &got);
    return wrong ? wrong : got == sizeof ear_tables ? NULL : "the ear's pack does not fit this program";
}
