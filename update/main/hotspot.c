#include "hotspot.h"
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include "bootloader_random.h"
#include "dns_reply.h"
#include "esp_check.h"
#include "esp_event.h"
#include "esp_hosted.h"
#include "esp_netif.h"
#include "esp_random.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "label.h"
#include "lwip/sockets.h"

// A toy without a sticker yet, such as a board on a desk: another name each time, so a phone never tries an old password
#define NAME "Jenny-"
#define NAME_DIGITS 4
#define PASSWORD_DIGITS 8
#define CHANNEL 6         // 2.4 GHz, which every phone has
#define PHONES 1
#define START_MS 10000
#define DNS_PORT 53
// Samsung phones only look for a page to show when its address is a public one, so 192.168.4.1 stays hidden.
// Behind this Wi-Fi there is no internet, so nothing real is ever reached or replaced by using one.
#define ADDRESS ESP_IP4TOADDR(4, 3, 2, 1)
#define MASK ESP_IP4TOADDR(255, 255, 255, 0)

static const char *TAG = "hotspot";
static atomic_int phones;
static atomic_bool up;

uint32_t hotspot_address(void) { return ADDRESS; }
bool hotspot_joined(void) { return atomic_load(&phones) > 0; }
void hotspot_stop(void) { esp_wifi_stop(); }

static void digits(char *out, int count)
{
    for (int i = 0; i < count; ++i) {
        uint8_t r;
        do esp_fill_random(&r, 1); while (r >= 250);  // so each digit is equally likely
        out[i] = '0' + r % 10;
    }
    out[count] = 0;
}

// Name and password from the sticker, or new ones, which are shown.
static void who_am_i(Label *me)
{
    if (label_read(me)) {
        printf("[update] Wi-Fi name: %s\n[update] password:   on its sticker\n", me->name);
        return;
    }
    *me = (Label){.name = NAME};
    bootloader_random_enable();  // the P4 has no radio of its own to make its random numbers random
    digits(me->name + strlen(me->name), NAME_DIGITS);
    digits(me->password, PASSWORD_DIGITS);
    bootloader_random_disable();
    printf("[update] this toy has no sticker yet (tools/make_sticker.py)\n[update] Wi-Fi name: %s\n[update] password:   %s\n", me->name, me->password);
}

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg, (void)base, (void)data;
    if (id == WIFI_EVENT_AP_START) atomic_store(&up, true);
    if (id == WIFI_EVENT_AP_STACONNECTED) {
        atomic_store(&phones, 1);
        printf("[update] a phone joined\n");
    }
    if (id == WIFI_EVENT_AP_STADISCONNECTED) {
        atomic_store(&phones, 0);
        printf("[update] the phone left\n");
    }
}

static void dns(void *unused)
{
    (void)unused;
    static uint8_t ask[DNS_MOST], answer[DNS_MOST];
    const int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_IP);
    const struct sockaddr_in here = {.sin_family = AF_INET, .sin_port = htons(DNS_PORT), .sin_addr.s_addr = ADDRESS};
    if (sock < 0 || bind(sock, (const struct sockaddr *)&here, sizeof here) < 0) {
        printf("[update] the page will not open by itself; type its address\n");
        vTaskDelete(NULL);
    }
    while (true) {
        struct sockaddr_in from;
        socklen_t from_len = sizeof from;
        const int got = recvfrom(sock, ask, sizeof ask, 0, (struct sockaddr *)&from, &from_len);
        if (got < 0) { vTaskDelay(pdMS_TO_TICKS(100)); continue; }
        const size_t len = dns_reply(ask, got, ADDRESS, answer, sizeof answer);
        if (len) sendto(sock, answer, len, 0, (const struct sockaddr *)&from, from_len);
    }
}

esp_err_t hotspot_start(void)
{
    ESP_RETURN_ON_ERROR(esp_netif_init(), TAG, "netif");
    ESP_RETURN_ON_ERROR(esp_event_loop_create_default(), TAG, "events");
    esp_netif_t *net = esp_netif_create_default_wifi_ap();
    ESP_RETURN_ON_FALSE(net, ESP_ERR_NO_MEM, TAG, "netif");
    ESP_RETURN_ON_ERROR(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL), TAG, "events");
    const esp_netif_ip_info_t ip = {.ip.addr = ADDRESS, .gw.addr = ADDRESS, .netmask.addr = MASK};
    ESP_RETURN_ON_ERROR(esp_netif_dhcps_stop(net), TAG, "address");
    ESP_RETURN_ON_ERROR(esp_netif_set_ip_info(net, &ip), TAG, "address");
    ESP_RETURN_ON_ERROR(esp_netif_dhcps_start(net), TAG, "address");
    ESP_RETURN_ON_FALSE(esp_hosted_init() == 0 && esp_hosted_connect_to_slave() == 0, ESP_FAIL, TAG, "the Wi-Fi chip");

    Label me;
    who_am_i(&me);
    wifi_config_t ap = {.ap = {.channel = CHANNEL, .max_connection = PHONES, .authmode = WIFI_AUTH_WPA2_PSK,
                               .pairwise_cipher = WIFI_CIPHER_TYPE_CCMP,  // AES alone: left out, it would offer the old TKIP as well
                               .beacon_interval = 100, .pmf_cfg = {.capable = true}}};
    ap.ap.ssid_len = strlen(me.name);
    memcpy(ap.ap.ssid, me.name, ap.ap.ssid_len);
    memcpy(ap.ap.password, me.password, strlen(me.password));  // the rest of it is 0
    const wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_RETURN_ON_ERROR(esp_wifi_init(&cfg), TAG, "init");
    ESP_RETURN_ON_ERROR(esp_wifi_set_storage(WIFI_STORAGE_RAM), TAG, "storage");
    ESP_RETURN_ON_ERROR(esp_wifi_set_mode(WIFI_MODE_AP), TAG, "mode");
    ESP_RETURN_ON_ERROR(esp_wifi_set_config(WIFI_IF_AP, &ap), TAG, "settings");
    ESP_RETURN_ON_ERROR(esp_wifi_start(), TAG, "start");
    for (int ms = 0; !atomic_load(&up) && ms < START_MS; ms += 100) vTaskDelay(pdMS_TO_TICKS(100));
    ESP_RETURN_ON_FALSE(atomic_load(&up), ESP_ERR_TIMEOUT, TAG, "start");
    ESP_RETURN_ON_FALSE(xTaskCreate(dns, "dns", 4096, NULL, 5, NULL) == pdPASS, ESP_ERR_NO_MEM, TAG, "dns");
    printf("[update] page:       http://" IPSTR "\n", IP2STR(&ip.ip));
    return ESP_OK;
}
