#include "bluetooth.h"
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bootloader_random.h"
#include "esp_check.h"
#include "esp_event.h"
#include "esp_hosted.h"
#include "esp_hosted_bt_host_stack.h"
#include "esp_timer.h"
#include "host/ble_gap.h"
#include "protocomm.h"
#include "protocomm_ble.h"
#include "protocomm_security2.h"
#include "receive.h"

// The app looks for this service (ToyBluetooth.kt): 4a454e4e-7b15-4f8a-9d27-6b1c0e5f7a31, here with its last byte first, as it goes
// through the air. Each thing in it has its own number in place of the 4e4e: bytes 12 and 13.
#define SERVICE {0x31, 0x7a, 0x5f, 0x0e, 0x1c, 0x6b, 0x27, 0x9d, 0x8a, 0x4f, 0x15, 0x7b, 0x4e, 0x4e, 0x45, 0x4a}
#define TALKS "1"            // how the app and the toy talk (receive.h). Another number: the app says that it needs an update
#define PROVE_MS 20000       // so long may a phone take to prove that it knows the secret
#define GUESSES 5            // a phone with the right secret never needs a second one

static const char *TAG = "bluetooth";
static protocomm_security2_params_t secret;
static atomic_int phone = BLE_HS_CONN_HANDLE_NONE, wrong;
static atomic_bool proved;
static _Atomic int64_t came_us;

bool bluetooth_proved(void) { return atomic_load(&proved); }
bool bluetooth_guessing(void) { return atomic_load(&wrong) >= GUESSES; }

static void hang_up(void)
{
    const int who = atomic_load(&phone);
    if (who != BLE_HS_CONN_HANDLE_NONE) ble_gap_terminate(who, BLE_ERR_REM_USER_CONN_TERM);
}

void bluetooth_send_away(void)
{
    if (atomic_load(&phone) == BLE_HS_CONN_HANDLE_NONE || atomic_load(&proved)) return;
    if (esp_timer_get_time() - atomic_load(&came_us) > PROVE_MS * 1000LL) hang_up();
}

static void on_phone(void *unused, esp_event_base_t base, int32_t what, void *data)
{
    (void)unused, (void)base;
    atomic_store(&proved, false);
    if (what == PROTOCOMM_TRANSPORT_BLE_CONNECTED) {
        atomic_store(&came_us, esp_timer_get_time());
        atomic_store(&phone, ((const protocomm_ble_event_t *)data)->conn_handle);
        printf("[update] a phone is here\n");
    } else {
        atomic_store(&phone, BLE_HS_CONN_HANDLE_NONE);
        printf("[update] the phone left\n");
    }
}

static void on_proof(void *unused, esp_event_base_t base, int32_t what, void *data)
{
    (void)unused, (void)base, (void)data;
    if (what == PROTOCOMM_SECURITY_SESSION_SETUP_OK) {
        atomic_store(&proved, true);
        printf("[update] it knows the secret on the sticker\n");
        return;
    }
    atomic_fetch_add(&wrong, 1);
    printf("[update] it does not know the secret on the sticker\n");
    hang_up();
}

static esp_err_t on_message(uint32_t session, const uint8_t *in, ssize_t size, uint8_t **out, ssize_t *out_size, void *unused)
{
    (void)unused;
    static uint32_t last = UINT32_MAX;
    static int64_t came;
    if (session != last || came != atomic_load(&came_us)) receive_forget();  // another phone, or the same one again
    last = session, came = atomic_load(&came_us);
    uint8_t *answer = malloc(PIECE_MOST);
    if (!answer) return ESP_ERR_NO_MEM;
    *out_size = receive(in, size > 0 ? size : 0, answer);
    *out = answer;  // protocomm encrypts it and frees it
    return ESP_OK;
}

esp_err_t bluetooth_start(const Label *me)
{
    bootloader_random_enable();  // the P4 has no radio of its own to make its random numbers random. It stays on: every phone needs some
    ESP_RETURN_ON_ERROR(esp_event_loop_create_default(), TAG, "events");
    ESP_RETURN_ON_ERROR(esp_event_handler_register(PROTOCOMM_TRANSPORT_BLE_EVENT, ESP_EVENT_ANY_ID, on_phone, NULL), TAG, "events");
    ESP_RETURN_ON_ERROR(esp_event_handler_register(PROTOCOMM_SECURITY_SESSION_EVENT, ESP_EVENT_ANY_ID, on_proof, NULL), TAG, "events");
    ESP_RETURN_ON_FALSE(esp_hosted_init() == 0 && esp_hosted_connect_to_slave() == 0, ESP_FAIL, TAG, "the radio chip");
    esp_hosted_bt_host_stack_cfg_t radio = ESP_HOSTED_BT_HOST_STACK_CONFIG_DEFAULT();
    ESP_RETURN_ON_ERROR(esp_hosted_bt_host_stack_setup(&radio), TAG, "the radio chip has no Bluetooth");

    protocomm_t *talk = protocomm_new();
    ESP_RETURN_ON_FALSE(talk, ESP_ERR_NO_MEM, TAG, "protocomm");
    secret = (protocomm_security2_params_t){.salt = (const char *)me->salt, .salt_len = sizeof me->salt,
                                            .verifier = (const char *)me->verifier, .verifier_len = sizeof me->verifier};
    ESP_RETURN_ON_ERROR(protocomm_set_security(talk, "prov-session", &protocomm_security2, &secret), TAG, "security");
    ESP_RETURN_ON_ERROR(protocomm_set_version(talk, "proto-ver", TALKS), TAG, "version");
    ESP_RETURN_ON_ERROR(protocomm_add_endpoint(talk, "jenny", on_message, NULL), TAG, "messages");

    protocomm_ble_name_uuid_t things[] = {{"prov-session", 0x0001}, {"proto-ver", 0x0002}, {"jenny", 0x0003}};
    protocomm_ble_config_t air = {.service_uuid = SERVICE, .nu_lookup = things, .nu_lookup_count = sizeof things / sizeof *things};
    strlcpy(air.device_name, me->name, sizeof air.device_name);
    ESP_RETURN_ON_ERROR(protocomm_ble_start(talk, &air), TAG, "start");
    printf("[update] phones can find %s\n", me->name);
    return ESP_OK;
}

void bluetooth_stop(void) { hang_up(); }
