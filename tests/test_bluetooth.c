// The toy's side of the Bluetooth link on a PC: its own code (update/main/bluetooth.c, receive.c, label.c) with Espressif's own
// security, but the air is a pipe. Built and run by tests/test_bluetooth.py, which is the phone. Each line is one thing:
//   come, go              a phone connects, or leaves             -> here, or gone when the toy has sent it away
//   wait SECONDS          time passes                             -> here, gone
//   NAME HEX              the phone writes this, and reads        -> = and the answer in hex, or no
//   state                 what the toy thinks                     -> proved guessing learned done
#include <assert.h>
#include <stdio.h>
#include <sys/random.h>
#include <unistd.h>
#include "../update/main/bluetooth.c"
#include "esp_partition.h"
#include "esp_random.h"

#define LONGEST 512  // what Bluetooth carries at once

static uint8_t flash[2][24 * 4096];
static const esp_partition_t parts[] = {{"shelf", 0, sizeof flash[0]}, {"label", 1, 4096}};
static struct { esp_event_base_t base; esp_event_handler_t to; } listeners[8];
static int listening;
static protocomm_t *air;
static int64_t now_us = 1;
static bool here, random_is_on;

const esp_partition_t *esp_partition_find_first(int type, int subtype, const char *name)
{
    (void)type, (void)subtype;
    for (int i = 0; i < 2; ++i) if (!strcmp(name, parts[i].label)) return &parts[i];
    return NULL;
}
static uint8_t *in(const esp_partition_t *p, size_t at, size_t size) { assert(at <= p->size && size <= p->size - at); return flash[p->address] + at; }
esp_err_t esp_partition_read(const esp_partition_t *p, size_t at, void *to, size_t size) { memcpy(to, in(p, at, size), size); return ESP_OK; }
esp_err_t esp_partition_write(const esp_partition_t *p, size_t at, const void *from, size_t size)
{
    uint8_t *to = in(p, at, size);
    for (size_t i = 0; i < size; ++i) to[i] &= ((const uint8_t *)from)[i];
    return ESP_OK;
}
esp_err_t esp_partition_erase_range(const esp_partition_t *p, size_t at, size_t size) { memset(in(p, at, size), 0xff, size); return ESP_OK; }

int64_t esp_timer_get_time(void) { return now_us; }
void bootloader_random_enable(void) { random_is_on = true; }
void esp_fill_random(void *to, size_t size) { assert(random_is_on && getrandom(to, size, 0) == (ssize_t)size); }
esp_err_t esp_event_loop_create_default(void) { return ESP_OK; }
esp_err_t esp_event_handler_register(esp_event_base_t base, int32_t id, esp_event_handler_t to, void *user)
{
    (void)id, (void)user;
    listeners[listening].base = base, listeners[listening++].to = to;
    return ESP_OK;
}
esp_err_t esp_event_post(esp_event_base_t base, int32_t id, const void *data, size_t size, int wait)
{
    (void)size, (void)wait;
    for (int i = 0; i < listening; ++i) if (listeners[i].base == base) listeners[i].to(NULL, base, id, (void *)data);
    return ESP_OK;
}

// What protocomm_nimble.c does
ESP_EVENT_DEFINE_BASE(PROTOCOMM_TRANSPORT_BLE_EVENT);
esp_err_t protocomm_ble_start(protocomm_t *talk, const protocomm_ble_config_t *how) { assert(how->device_name[0]); air = talk; return ESP_OK; }
static void come_or_go(bool comes)
{
    const protocomm_ble_event_t event = {.conn_handle = 0};
    here = comes;
    if (comes) protocomm_open_session(air, 0); else protocomm_close_session(air, 0);
    esp_event_post(PROTOCOMM_TRANSPORT_BLE_EVENT, comes ? PROTOCOMM_TRANSPORT_BLE_CONNECTED : PROTOCOMM_TRANSPORT_BLE_DISCONNECTED, &event, sizeof event, 0);
}
static bool send_away;
int ble_gap_terminate(uint16_t who, uint8_t why) { (void)why; assert(who == 0); send_away = true; return 0; }

static size_t load(const char *name, uint8_t *to, size_t room)
{
    FILE *file = fopen(name, "rb");
    assert(file);
    const size_t got = fread(to, 1, room, file);
    fclose(file);
    return got;
}

int main(int count, char **args)  // the label
{
    assert(count == 2);
    memset(flash, 0xff, sizeof flash);
    load(args[1], flash[1], 4096);
    FILE *out = fdopen(dup(1), "w");
    if (!out || !freopen("/dev/null", "w", stdout)) return 1;  // the toy's own messages
    static Label me;
    if (!label_read(&me) || bluetooth_start(&me) != ESP_OK) return 2;
    static char line[8192], name[32], hex[8000];
    while (fgets(line, sizeof line, stdin)) {
        hex[0] = 0;
        sscanf(line, "%31s %7999s", name, hex);
        if (!strcmp(name, "state")) {
            fprintf(out, "%d %d %d %d\n", bluetooth_proved(), bluetooth_guessing(), receive_learned(), receive_done());
        } else if (!strcmp(name, "come") || !strcmp(name, "go") || !strcmp(name, "wait")) {
            if (!strcmp(name, "wait")) now_us += atoi(hex) * 1000000LL; else if (here != (name[0] == 'c')) come_or_go(name[0] == 'c');
            bluetooth_send_away();
            if (send_away) send_away = false, come_or_go(false);
            fprintf(out, "%s\n", here ? "here" : "gone");
        } else {
            const size_t size = strlen(hex) / 2;
            uint8_t *data = malloc(size ? size : 1), *answer = NULL;  // exactly as long as it is, so that a byte too far is found
            for (size_t i = 0; i < size; ++i) sscanf(hex + 2 * i, "%2hhx", &data[i]);
            ssize_t answer_size = 0;
            const bool good = here && size <= LONGEST && protocomm_req_handle(air, name, 0, data, size, &answer, &answer_size) == ESP_OK;
            free(data);
            if (good) {
                assert(answer_size <= LONGEST);
                fputc('=', out);
                for (ssize_t i = 0; i < answer_size; ++i) fprintf(out, "%02x", answer[i]);
                fputc('\n', out);
            } else fprintf(out, "no\n");
            free(answer);
            if (send_away) send_away = false, come_or_go(false);
        }
        fflush(out);
    }
    return 0;
}
