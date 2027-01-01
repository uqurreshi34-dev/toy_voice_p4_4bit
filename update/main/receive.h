// What the app sends: packs to keep, packs to take off, and that it is done. Nothing is kept unless it is signed by us, and
// until the very last write the toy goes on with the pack it had.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

esp_err_t receive_start(void);
void receive_stop(void);
bool receive_done(void);         // the app has nothing more
bool receive_learned(void);      // at least one pack came
int64_t receive_last_us(void);   // when the phone last did something (esp_timer time)
