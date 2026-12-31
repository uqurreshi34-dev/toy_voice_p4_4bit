#include "receive.h"
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "esp_http_server.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "hotspot.h"
#include "mbedtls/ecdsa.h"
#include "mbedtls/sha256.h"
#include "words.h"

#define KEY_SIZE 65          // a point on P-256: 4, x, y
#define NUMBER_SIZE 32       // r and s of a signature
#define SERVER_STACK 12288   // checking a signature takes a few KB
#define SLOW_MOST 5          // so many times in a row may the phone send nothing

extern const char page_html[] asm("_binary_page_html_start");
extern const uint8_t key[] asm("_binary_update_key_bin_start"), key_end[] asm("_binary_update_key_bin_end");

static httpd_handle_t server;
static atomic_bool done, to_browser;
static _Atomic int64_t last_us;

bool receive_done(void) { return atomic_load(&done); }
int64_t receive_last_us(void) { return atomic_load(&last_us); }
void receive_stop(void) { httpd_stop(server); }
static void phone_is_here(void) { atomic_store(&last_us, esp_timer_get_time()); }

static bool signed_by_us(const Words *w)
{
    uint8_t hash[32];
    mbedtls_ecp_group curve;
    mbedtls_ecp_point ours;
    mbedtls_mpi r, s;
    mbedtls_ecp_group_init(&curve);
    mbedtls_ecp_point_init(&ours);
    mbedtls_mpi_init(&r);
    mbedtls_mpi_init(&s);
    const bool good = key_end - key == KEY_SIZE
        && !mbedtls_sha256((const uint8_t *)w, WORDS_SIGNED, hash, 0)
        && !mbedtls_ecp_group_load(&curve, MBEDTLS_ECP_DP_SECP256R1)
        && !mbedtls_ecp_point_read_binary(&curve, &ours, key, KEY_SIZE)
        && !mbedtls_ecp_check_pubkey(&curve, &ours)
        && !mbedtls_mpi_read_binary(&r, w->signature, NUMBER_SIZE)
        && !mbedtls_mpi_read_binary(&s, w->signature + NUMBER_SIZE, NUMBER_SIZE)
        && !mbedtls_ecdsa_verify(&curve, hash, sizeof hash, &ours, &r, &s);
    mbedtls_mpi_free(&s);
    mbedtls_mpi_free(&r);
    mbedtls_ecp_point_free(&ours);
    mbedtls_ecp_group_free(&curve);
    return good;
}

static bool whole(const Words *w, const uint8_t *packed)
{
    uint8_t hash[32];
    return !mbedtls_sha256(packed, w->packed, hash, 0) && !memcmp(hash, w->sha256, sizeof hash);
}

// NULL when the update is in, otherwise why not.
static const char *take_in(const uint8_t *file, size_t size)
{
    Words w;
    if (size < sizeof w) return "This is not an update for the toy.";
    memcpy(&w, file, sizeof w);
    if (w.magic != WORDS_MAGIC) return "This is not an update for the toy.";
    if (!signed_by_us(&w)) return "This update was not made by us, so she did not take it.";
    if (w.packed != size - sizeof w || !whole(&w, file + sizeof w)) return "The update did not arrive whole. Please send it again.";

    Words now;
    const int in_use = words_newest(&now);
    if (in_use >= 0 && w.number == now.number) return "She already knows this one.";
    if (in_use >= 0 && w.number < now.number) return "She already has a newer update.";

    const int slot = in_use < 0 ? 0 : (in_use + 1) % WORDS_SLOTS;
    const esp_partition_t *flash = words_slot(slot);
    if (!flash) return "This toy has no room for updates.";
    if (esp_partition_erase_range(flash, 0, flash->size) != ESP_OK
        || esp_partition_write(flash, WORDS_FIRST, file + sizeof w, w.packed) != ESP_OK) return "She could not write it down. Please try again.";

    brain_t *brain = heap_caps_calloc(1, sizeof *brain, MALLOC_CAP_SPIRAM);  // does it really work, before it counts?
    uint32_t number;
    const char *wrong = brain ? words_open(brain, NULL, &number, slot, &w) : "no memory";
    heap_caps_free(brain);
    if (wrong) {
        printf("[update] it does not work here: %s\n", wrong);
        return "This update does not fit this toy, so she kept what she had.";
    }
    Words kept;
    if (words_commit(slot, &w) != ESP_OK || !words_head(slot, &kept) || memcmp(&kept, &w, sizeof w)) return "She could not write it down. Please try again.";
    printf("[update] update %u is in\n", (unsigned)w.number);
    return NULL;
}

static esp_err_t answer(httpd_req_t *req, const char *status, const char *words)
{
    httpd_resp_set_status(req, status);
    httpd_resp_set_type(req, "text/plain");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_sendstr(req, words);
}

static esp_err_t refuse(httpd_req_t *req, const char *why)
{
    printf("[update] refused: %s\n", why);
    answer(req, "400 Bad Request", why);
    return ESP_FAIL;  // and the connection is closed: the rest of what it sends is not wanted
}

static esp_err_t take_update(httpd_req_t *req)
{
    phone_is_here();
    if (atomic_load(&done)) return answer(req, "200 OK", "Done");
    const size_t size = req->content_len;
    if (size < sizeof(Words)) return refuse(req, "This is not an update for the toy.");
    if (size > sizeof(Words) + words_room()) return refuse(req, "This file is too big to be an update.");
    uint8_t *file = heap_caps_malloc(size, MALLOC_CAP_SPIRAM);
    if (!file) return refuse(req, "She has no room for it.");
    size_t got = 0;
    for (int slow = 0; got < size && slow < SLOW_MOST;) {
        const int n = httpd_req_recv(req, (char *)file + got, size - got);
        if (n == HTTPD_SOCK_ERR_TIMEOUT) { ++slow; continue; }
        if (n <= 0) break;
        got += n;
        slow = 0;
        phone_is_here();
    }
    printf("[update] %u of %u bytes arrived\n", (unsigned)got, (unsigned)size);
    const char *why = got < size ? "The update did not arrive whole. Please send it again." : take_in(file, size);
    heap_caps_free(file);
    if (why) return refuse(req, why);
    const esp_err_t sent = answer(req, "200 OK", "Done");
    atomic_store(&done, true);
    return sent;
}

static esp_err_t send_page(httpd_req_t *req)
{
    phone_is_here();
    char browser[200] = "?";
    httpd_req_get_hdr_value_str(req, "User-Agent", browser, sizeof browser);
    printf("[update] the page was opened by: %s\n", browser);
    httpd_resp_set_type(req, "text/html");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_sendstr(req, page_html);
}

// The page wants to go on in the phone's real browser. From now on the phone is told that it has signed in, so that it stays
// on this Wi-Fi and lets every app use it.
static esp_err_t leave_for_browser(httpd_req_t *req)
{
    phone_is_here();
    printf("[update] going on in the browser\n");
    atomic_store(&to_browser, true);
    return answer(req, "200 OK", "ok");
}

static bool is_phones_question(const char *uri)  // "am I on the internet?": /generate_204 and /gen_204, on several sites
{
    const size_t n = strcspn(uri, "?");
    return n >= 4 && !memcmp(uri + n - 4, "_204", 4);
}

// Any other address leads to the toy's page. This is how a phone notices that there is a page to show.
static esp_err_t lead_to_page(httpd_req_t *req, httpd_err_code_t err)
{
    (void)err;
    if (atomic_load(&to_browser) && is_phones_question(req->uri)) {
        httpd_resp_set_status(req, "204 No Content");
        return httpd_resp_send(req, NULL, 0);
    }
    const esp_ip4_addr_t here = {hotspot_address()};
    char where[32];
    snprintf(where, sizeof where, "http://" IPSTR "/", IP2STR(&here));
    httpd_resp_set_status(req, "302 Found");
    httpd_resp_set_hdr(req, "Location", where);
    return httpd_resp_sendstr(req, "Jenny's page is at the toy's own address.");
}

esp_err_t receive_start(void)
{
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.lru_purge_enable = true;
    cfg.stack_size = SERVER_STACK;
    const httpd_uri_t places[] = {
        {.uri = "/", .method = HTTP_GET, .handler = send_page},
        {.uri = "/update", .method = HTTP_POST, .handler = take_update},
        {.uri = "/browser", .method = HTTP_POST, .handler = leave_for_browser},
    };
    esp_err_t err = httpd_start(&server, &cfg);
    for (size_t i = 0; err == ESP_OK && i < sizeof places / sizeof *places; ++i) err = httpd_register_uri_handler(server, &places[i]);
    return err == ESP_OK ? httpd_register_err_handler(server, HTTPD_404_NOT_FOUND, lead_to_page) : err;
}
