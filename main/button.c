#include "button.h"
#include "board_p4_nano.h"

#define UP_FIRST 2  // a press counts only after it was up for this many looks: contacts bounce for a few ms

static int up;  // looks in a row that found it up. None yet: a button held while the toy starts is not a press

esp_err_t button_init(void)
{
    const gpio_config_t pin = {
        .pin_bit_mask = 1ULL << BOARD_TALK_BUTTON,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    return gpio_config(&pin);
}

bool button_pressed(void)
{
    if (gpio_get_level(BOARD_TALK_BUTTON)) {
        if (up < UP_FIRST) ++up;
        return false;
    }
    const bool press = up >= UP_FIRST;
    up = 0;
    return press;
}
