#include "update_mode.h"
#include <stdatomic.h>
#include <stdio.h>
#include "board_p4_nano.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define LOOK_MS 100

static atomic_bool wanted;

static void look(void *unused)
{
    (void)unused;
    static int down_ms;
    down_ms = gpio_get_level(BOARD_TALK_BUTTON) ? 0 : down_ms + LOOK_MS;
    if (down_ms == UPDATE_HOLD_MS) atomic_store(&wanted, true);
}

void update_mode_watch(void)
{
    esp_timer_handle_t timer;
    const esp_timer_create_args_t every = {.callback = look, .name = "update"};
    if (esp_timer_create(&every, &timer) != ESP_OK || esp_timer_start_periodic(timer, LOOK_MS * 1000) != ESP_OK)
        printf("[update] the button cannot be watched\n");
}

bool update_mode_wanted(void) { return atomic_exchange(&wanted, false); }

void update_mode_start(void)
{
    const esp_partition_t *mode = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_0, NULL);
    const esp_err_t err = mode ? esp_ota_set_boot_partition(mode) : ESP_ERR_NOT_FOUND;  // it checks the whole program first
    if (err != ESP_OK) {
        printf("[update] this toy has no update mode: %s\n", esp_err_to_name(err));
        return;
    }
    // Started with the button down, the chip would wait for a cable instead.
    while (!gpio_get_level(BOARD_TALK_BUTTON)) vTaskDelay(pdMS_TO_TICKS(LOOK_MS));
    vTaskDelay(pdMS_TO_TICKS(LOOK_MS));
    printf("[update] starting the update mode\n");
    fflush(stdout);
    esp_restart();
}
