#include "ear_memory.h"
#include <stdint.h>
#include "esp32p4/rom/cache.h"
#include "ear_tables.h"
#include "sdkconfig.h"

// The program's constants, from the linker: the front's tables are nearly all of them.
extern const uint8_t _rodata_start[], _rodata_end[];

void ear_memory_fetch_ahead(bool on)
{
    if (!on) {
        Cache_Disable_L2_Cache_Autoload();
        return;
    }
    const uint32_t line = CONFIG_CACHE_L2_CACHE_LINE_SIZE, first = (uint32_t)_rodata_start & ~(line - 1),
                   body = (uint32_t)ear_tables & ~(line - 1);
    const struct l1_dcache_l2_autoload_config ahead = {
        .order = CACHE_AUTOLOAD_POSITIVE,
        .trigger = CACHE_AUTOLOAD_BOTH_TRIGGER,
        .ena0 = 1,
        .addr0 = first,
        .size0 = ((uint32_t)_rodata_end - first) & ~(line - 1),
        .ena1 = 1,
        .addr1 = body,
        .size1 = EAR_TABLES_SIZE & ~(line - 1),
    };
    Cache_Config_L2_Cache_Autoload(&ahead);
    Cache_Enable_L2_Cache_Autoload();
}
