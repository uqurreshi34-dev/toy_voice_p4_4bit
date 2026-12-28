// The microphone's and the button's wiring on the Waveshare ESP32-P4-NANO-WIFI6-DB (docs.waveshare.com/ESP32-P4-NANO-WIFI6-DB), as in
// Jenny's project. Another board needs only its own copy of this file.
#pragma once
#include "driver/gpio.h"

// ES8311 sound chip: settings over I2C, sound over I2S
#define BOARD_I2C_SDA GPIO_NUM_7
#define BOARD_I2C_SCL GPIO_NUM_8
#define BOARD_ES8311_ADDR 0x18
#define BOARD_I2S_MCLK GPIO_NUM_13
#define BOARD_I2S_BCLK GPIO_NUM_12
#define BOARD_I2S_WS GPIO_NUM_10
#define BOARD_I2S_DIN GPIO_NUM_11  // microphone, sound chip to P4
#define BOARD_I2S_DOUT GPIO_NUM_9  // speaker, P4 to sound chip
#define BOARD_AMPLIFIER GPIO_NUM_53  // the speaker's amplifier: on when high
#define BOARD_AMPLIFIER_WAKES_MS 250  // from then until it plays: 120 to 240 ms in the data sheets of the NS4150 family

// The talk button: the board's BOOT button, which joins the pin to ground. The chip itself looks at it only while it
// starts. It shares its pin with the network socket, which must stay empty. A toy gives its button a pin of its own.
#define BOARD_TALK_BUTTON GPIO_NUM_35
