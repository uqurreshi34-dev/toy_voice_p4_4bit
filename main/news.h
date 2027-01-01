// What the update mode tells the toy when it makes her start again, so that she can say it. It lies in a place which a
// restart does not touch and the chip's own software does not use; without power it is gone, and then there is no news.
#pragma once
#include <stdint.h>
#include "esp_system.h"
#include "soc/lp_system_reg.h"
#include "soc/soc.h"

typedef enum { NEWS_NONE, NEWS_LEARNED, NEWS_NOTHING_NEW } News;

#define NEWS_PLACE LP_SYSTEM_REG_LP_STORE15_REG
#define NEWS_MARK 0x4e455700u  // "NEW", and the news in the last byte

static inline void news_leave(News news) { REG_WRITE(NEWS_PLACE, NEWS_MARK | news); }

static inline News news_take(void)  // once: after that there is none
{
    const uint32_t found = REG_READ(NEWS_PLACE);
    REG_WRITE(NEWS_PLACE, 0);
    if (esp_reset_reason() != ESP_RST_SW || (found & ~0xffu) != NEWS_MARK) return NEWS_NONE;
    return (News)(found & 0xff);
}
