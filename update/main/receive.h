// The page for the phone, and what it sends. Nothing is kept unless it is signed by us, newer than what is there, meant for
// this toy, and her brain opens with it. Until the very last write the toy goes on using what it had.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

esp_err_t receive_start(void);
void receive_stop(void);
bool receive_done(void);         // an update is in
int64_t receive_last_us(void);   // when the phone last did something (esp_timer time)
