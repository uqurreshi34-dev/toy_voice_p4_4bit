#include "sound.h"
#include <stdatomic.h>
#include <stdio.h>
#include "board_p4_nano.h"
#include "driver/i2c_master.h"
#include "driver/i2s_std.h"
#include "esp_check.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "sound";

#define I2C_SPEED_HZ 100000
#define I2C_TIMEOUT_MS 50
#define DMA_BLOCKS 16  // 16 blocks of 10 ms: room to be late by 0.16 s without losing sound
#define DMA_SAMPLES (SOUND_RATE / 100)
// Jenny peaks near -11.5 dB of full scale: 6 dB more leaves 5.5 dB.
#ifndef SPEAKER_DB
#define SPEAKER_DB 6.0
#endif
#define CHECK_BLOCKS 50      // half a second to measure how fast sound comes in
#define RATE_TOLERANCE 0.05  // timing a half second is only this exact

static i2c_master_dev_handle_t codec;
static i2s_chan_handle_t sound_in, sound_out;
static atomic_bool loopback;

// The ES8311 as slave, MCLK 4.096 MHz = 256 x 16 kHz: the steps of Espressif's own es8311 driver, in its order.
static const uint8_t RESET[][2] = {{0x00, 0x1F}};
static const uint8_t SETUP[][2] = {
    {0x00, 0x00}, {0x00, 0x80},                              // out of reset, power on
    {0x01, 0x3F}, {0x02, 0x00}, {0x03, 0x10}, {0x04, 0x10},  // all clocks on, dividers for this MCLK and rate
    {0x05, 0x00}, {0x06, 0x03}, {0x07, 0x00}, {0x08, 0xFF},
    {0x09, 0x0C}, {0x0A, 0x0C},                              // 16-bit I2S both ways
    {0x0D, 0x01}, {0x0E, 0x02}, {0x12, 0x00}, {0x13, 0x10},  // analogue parts on
    {0x1C, 0x6A}, {0x37, 0x08},                              // the steady offset filtered out
    {0x17, 0xBF}, {0x14, 0x1A},                              // microphone at 0 dB, its amplifier at 30 dB
    {0x16, 0x04},                                            // digital gain 24 dB
    {0x32, 0xBF + (int)(2 * SPEAKER_DB)}, {0x31, 0x00},      // the speaker at SPEAKER_DB (0.5 dB a step), not muted
};

static esp_err_t codec_open(void)
{
    const i2c_master_bus_config_t bus_config = {
        .i2c_port = -1,
        .sda_io_num = BOARD_I2C_SDA,
        .scl_io_num = BOARD_I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    const i2c_device_config_t device = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = BOARD_ES8311_ADDR, .scl_speed_hz = I2C_SPEED_HZ};
    i2c_master_bus_handle_t bus;
    ESP_RETURN_ON_ERROR(i2c_new_master_bus(&bus_config, &bus), TAG, "I2C bus");
    ESP_RETURN_ON_ERROR(i2c_master_bus_add_device(bus, &device, &codec), TAG, "I2C device");
    uint8_t id[2] = {0};
    for (int i = 0; i < 2; ++i) {
        const uint8_t reg = 0xFD + i;
        ESP_RETURN_ON_ERROR(i2c_master_transmit_receive(codec, &reg, 1, &id[i], 1, I2C_TIMEOUT_MS), TAG, "the ES8311 does not answer");
    }
    ESP_RETURN_ON_FALSE(id[0] == 0x83 && id[1] == 0x11, ESP_ERR_NOT_FOUND, TAG, "not an ES8311: %02x %02x", id[0], id[1]);
    return ESP_OK;
}

static esp_err_t codec_write(const uint8_t (*settings)[2], size_t count)
{
    for (size_t i = 0; i < count; ++i)
        ESP_RETURN_ON_ERROR(i2c_master_transmit(codec, settings[i], 2, I2C_TIMEOUT_MS), TAG, "setting %02x", settings[i][0]);
    return ESP_OK;
}

static esp_err_t sound_open(void)
{
    i2s_chan_config_t channel = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO, I2S_ROLE_MASTER);
    channel.dma_desc_num = DMA_BLOCKS;
    channel.dma_frame_num = DMA_SAMPLES;
    channel.auto_clear = true;  // silence, not old sound, when nothing is being said
    ESP_RETURN_ON_ERROR(i2s_new_channel(&channel, &sound_out, &sound_in), TAG, "I2S channel");
    const i2s_std_config_t config = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(SOUND_RATE),  // MCLK = 256 x rate
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {.mclk = BOARD_I2S_MCLK, .bclk = BOARD_I2S_BCLK, .ws = BOARD_I2S_WS, .dout = BOARD_I2S_DOUT, .din = BOARD_I2S_DIN},
    };
    ESP_RETURN_ON_ERROR(i2s_channel_init_std_mode(sound_out, &config), TAG, "I2S mode, out");
    ESP_RETURN_ON_ERROR(i2s_channel_init_std_mode(sound_in, &config), TAG, "I2S mode, in");
    ESP_RETURN_ON_ERROR(i2s_channel_enable(sound_out), TAG, "speaker on");
    return i2s_channel_enable(sound_in);
}

static atomic_bool amplifier_on;
static atomic_llong amplifier_since;  // esp_timer time

void sound_amplifier(bool on)
{
    if (on && !atomic_load(&amplifier_on)) atomic_store(&amplifier_since, esp_timer_get_time());
    atomic_store(&amplifier_on, on);
    gpio_set_level(BOARD_AMPLIFIER, on);
}

int64_t sound_amplifier_wakes_us(void)
{
    if (!atomic_load(&amplifier_on)) return 0;
    const int64_t left = atomic_load(&amplifier_since) + BOARD_AMPLIFIER_WAKES_MS * 1000LL - esp_timer_get_time();
    return left > 0 ? left : 0;
}

esp_err_t sound_init(void)
{
    const gpio_config_t amplifier = {.pin_bit_mask = 1ULL << BOARD_AMPLIFIER, .mode = GPIO_MODE_OUTPUT};
    ESP_RETURN_ON_ERROR(gpio_config(&amplifier), TAG, "amplifier pin");
    sound_amplifier(false);
    ESP_RETURN_ON_ERROR(codec_open(), TAG, "sound chip");
    ESP_RETURN_ON_ERROR(sound_open(), TAG, "sound in");  // MCLK must run before the sound chip is set up
    ESP_RETURN_ON_ERROR(codec_write(RESET, sizeof RESET / sizeof RESET[0]), TAG, "reset");
    vTaskDelay(pdMS_TO_TICKS(20));
    ESP_RETURN_ON_ERROR(codec_write(SETUP, sizeof SETUP / sizeof SETUP[0]), TAG, "settings");
    int16_t start[DMA_SAMPLES];
    for (int i = 0; i < 30; ++i) ESP_RETURN_ON_ERROR(sound_hear(start, DMA_SAMPLES), TAG, "no sound");  // 0.3 s to settle

    // Sound at the wrong speed still looks like sound, but no model understands it: measure it.
    const int64_t t0 = esp_timer_get_time();
    for (int i = 0; i < CHECK_BLOCKS; ++i) ESP_RETURN_ON_ERROR(sound_hear(start, DMA_SAMPLES), TAG, "no sound");
    const double rate = CHECK_BLOCKS * DMA_SAMPLES * 1e6 / (esp_timer_get_time() - t0);
    ESP_RETURN_ON_FALSE(rate > SOUND_RATE * (1 - RATE_TOLERANCE) && rate < SOUND_RATE * (1 + RATE_TOLERANCE),
                        ESP_ERR_INVALID_STATE, TAG, "sound comes in at %.0f samples a second, not %d", rate, SOUND_RATE);
    return ESP_OK;
}

// Register 0x44 of the ES8311, bits 4 to 6: what the chip sends. 0: the microphone in both slots; 4: what the speaker plays
// in the left slot and the microphone in the right one.
#define SENDS_REGISTER 0x44
#define SENDS_MASK 0x70
#define SENDS_BOTH 0x40

esp_err_t sound_loopback(bool on)
{
    const uint8_t which = SENDS_REGISTER;
    uint8_t now = 0;
    ESP_RETURN_ON_ERROR(i2c_master_transmit_receive(codec, &which, 1, &now, 1, I2C_TIMEOUT_MS), TAG, "loopback");
    const uint8_t setting[][2] = {{SENDS_REGISTER, (uint8_t)((now & ~SENDS_MASK) | (on ? SENDS_BOTH : 0))}};
    ESP_RETURN_ON_ERROR(codec_write(setting, 1), TAG, "loopback");
    atomic_store(&loopback, on);
    return ESP_OK;
}

bool sound_loopback_works(void)
{
    int16_t microphone[DMA_SAMPLES], played[DMA_SAMPLES];
    bool alive = false;
    for (int i = 0; i < DMA_BLOCKS + CHECK_BLOCKS; ++i) {
        if (sound_hear_both(microphone, played, DMA_SAMPLES) != ESP_OK) return false;
        if (i < DMA_BLOCKS) continue;  // from before the setting
        for (int k = 0; k < DMA_SAMPLES; ++k) {
            if (played[k]) return false;  // no microphone is ever this quiet, and the speaker plays nothing
            alive |= microphone[k] != microphone[0];
        }
    }
    return alive;
}

// The sound chip sends its one microphone in both slots: the left one is kept. (Asked for one slot only, this chip
// still hands over both: every sample twice, so speech at half speed.)
esp_err_t sound_hear(int16_t *sound, size_t count) { return sound_hear_both(sound, NULL, count); }

esp_err_t sound_hear_both(int16_t *sound, int16_t *played, size_t count)
{
    static int16_t both[2 * DMA_SAMPLES];
    while (count > 0) {
        const size_t n = count < DMA_SAMPLES ? count : DMA_SAMPLES, bytes = 2 * n * sizeof *both;
        size_t got = 0;
        const esp_err_t err = i2s_channel_read(sound_in, both, bytes, &got, 1000);
        if (err != ESP_OK) return err;
        if (got != bytes) return ESP_ERR_INVALID_SIZE;
        const int microphone = atomic_load(&loopback) ? 1 : 0;
        for (size_t i = 0; i < n; ++i) sound[i] = both[2 * i + microphone];
        if (played) {
            for (size_t i = 0; i < n; ++i) played[i] = both[2 * i];
            played += n;
        }
        sound += n;
        count -= n;
    }
    return ESP_OK;
}

// The same sound in both slots: the chip plays the left one.
esp_err_t sound_say(const int16_t *sound, size_t count)
{
    static int16_t both[2 * DMA_SAMPLES];
    while (count > 0) {
        const size_t n = count < DMA_SAMPLES ? count : DMA_SAMPLES;
        for (size_t i = 0; i < n; ++i) both[2 * i] = both[2 * i + 1] = sound[i];
        size_t put = 0;
        const esp_err_t err = i2s_channel_write(sound_out, both, 2 * n * sizeof *both, &put, 1000);
        if (err != ESP_OK) return err;
        sound += n;
        count -= n;
    }
    return ESP_OK;
}
