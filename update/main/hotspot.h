// The toy's own Wi-Fi, with nothing behind it: no internet, one phone, a new name and password every time.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

esp_err_t hotspot_start(void);   // prints its name, password and address for the grown-up
void hotspot_stop(void);
uint32_t hotspot_address(void);  // in network byte order
bool hotspot_joined(void);       // a phone is on it now
