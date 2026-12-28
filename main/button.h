// The talk button: pressed once, the toy listens, as after the wake word. No need to hold it.
#pragma once
#include <stdbool.h>
#include "esp_err.h"

esp_err_t button_init(void);
bool button_pressed(void);  // ask every block of sound: true once for each press, the moment it goes down
