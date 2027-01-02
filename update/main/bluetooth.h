// The toy's Bluetooth, only while the update mode runs. One phone at a time, and it may say nothing before it has proved that
// it knows the secret on the toy's sticker. The toy proves the same to the phone, and the secret never goes through the air.
// From then on everything is encrypted. This is Espressif's protocomm with its security 2 (SRP6a and AES-256-GCM).
#pragma once
#include <stdbool.h>
#include "esp_err.h"
#include "label.h"

esp_err_t bluetooth_start(const Label *me);  // me stays where it is
void bluetooth_stop(void);
bool bluetooth_proved(void);         // a phone is here that knows the secret
void bluetooth_send_away(void);      // a phone that takes too long to prove it. Call this now and then
bool bluetooth_guessing(void);       // somebody keeps trying with a wrong secret
