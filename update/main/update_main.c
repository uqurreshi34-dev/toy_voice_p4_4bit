// The toy's update mode. The toy starts it when a grown-up holds the talk button (main/update_mode.c). It shows itself
// to phones over Bluetooth, takes packs from the app and becomes the toy again; also when nobody comes, when something fails, and after a loss
// of power, because the first thing it does is to choose the toy for the next start.
#include <stdio.h>
#include "bluetooth.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "label.h"
#include "news.h"
#include "nvs_flash.h"
#include "receive.h"

#define NOBODY_S 60        // no phone that knows the secret on the sticker
#define WAIT_S 300         // a phone that is here and does nothing
#define LONGEST_S 900      // whatever happens
#define GOODBYE_MS 2000    // the phone gets its answer before the Bluetooth goes

static void be_the_toy_again(const char *why)
{
    news_leave(receive_learned() ? NEWS_LEARNED : NEWS_NOTHING_NEW);
    printf("[update] %s. Back to the toy\n", why);
    fflush(stdout);
    vTaskDelay(pdMS_TO_TICKS(100));
    esp_restart();
}

void app_main(void)
{
    printf("\n[update] UPDATE MODE\n");
    const esp_partition_t *toy = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_FACTORY, NULL);
    ESP_ERROR_CHECK(toy ? esp_ota_set_boot_partition(toy) : ESP_ERR_NOT_FOUND);

    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        err = nvs_flash_init();
    }
    static Label me;
    if (!label_read(&me)) be_the_toy_again("this toy has no sticker yet (tools/make_sticker.py)");
    if (err == ESP_OK) err = bluetooth_start(&me);
    if (err != ESP_OK) {
        printf("[update] %s\n", esp_err_to_name(err));
        be_the_toy_again("Bluetooth did not start");
    }
    const int64_t began = esp_timer_get_time();
    int64_t alone = began;     // since when there is no phone
    const char *why = NULL;
    while (!why) {
        vTaskDelay(pdMS_TO_TICKS(200));
        const int64_t now = esp_timer_get_time(), last = receive_last_us() > began ? receive_last_us() : began;
        bluetooth_send_away();
        if (bluetooth_proved()) alone = now;
        if (receive_done()) why = "done";
        else if (bluetooth_guessing()) why = "somebody is guessing the secret";
        else if (now - alone > NOBODY_S * 1000000LL) why = "no phone came";
        else if (now - last > WAIT_S * 1000000LL) why = "nobody sent anything";
        else if (now - began > LONGEST_S * 1000000LL) why = "the time is up";
    }
    vTaskDelay(pdMS_TO_TICKS(GOODBYE_MS));
    bluetooth_stop();
    be_the_toy_again(why);
}
