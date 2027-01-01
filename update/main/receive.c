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
#include "shelf.h"

#define KEY_SIZE 65          // a point on P-256: 4, x, y
#define NUMBER_SIZE 32       // r and s of a signature
#define SERVER_STACK 12288   // checking a signature takes a few KB
#define SLOW_MOST 5          // so many times in a row may the phone send nothing
#define LINE_MOST 32         // a topic of 15 letters and two numbers
#define NOT_A_PACK "This is not a pack for the toy."
#define CUT_SHORT "The pack did not arrive whole. Please send it again."

extern const char page_html[] asm("_binary_page_html_start");
extern const uint8_t key[] asm("_binary_update_key_bin_start"), key_end[] asm("_binary_update_key_bin_end");

static httpd_handle_t server;
static atomic_bool done, learned;
static _Atomic int64_t last_us;

bool receive_done(void) { return atomic_load(&done); }
bool receive_learned(void) { return atomic_load(&learned); }
int64_t receive_last_us(void) { return atomic_load(&last_us); }
void receive_stop(void) { httpd_stop(server); }
static void phone_is_here(void) { atomic_store(&last_us, esp_timer_get_time()); }

static bool signed_by_us(const Pack *p)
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
        && !mbedtls_sha256((const uint8_t *)p, PACK_SIGNED, hash, 0)
        && !mbedtls_ecp_group_load(&curve, MBEDTLS_ECP_DP_SECP256R1)
        && !mbedtls_ecp_point_read_binary(&curve, &ours, key, KEY_SIZE)
        && !mbedtls_ecp_check_pubkey(&curve, &ours)
        && !mbedtls_mpi_read_binary(&r, p->signature, NUMBER_SIZE)
        && !mbedtls_mpi_read_binary(&s, p->signature + NUMBER_SIZE, NUMBER_SIZE)
        && !mbedtls_ecdsa_verify(&curve, hash, sizeof hash, &ours, &r, &s);
    mbedtls_mpi_free(&s);
    mbedtls_mpi_free(&r);
    mbedtls_ecp_point_free(&ours);
    mbedtls_ecp_group_free(&curve);
    return good;
}

static bool whole(const Pack *p, const uint8_t *packed)
{
    uint8_t hash[32];
    return !mbedtls_sha256(packed, p->packed, hash, 0) && !memcmp(hash, p->sha256, sizeof hash);
}

// NULL when she has the pack, otherwise why not.
static const char *take_in(const uint8_t *file, size_t size)
{
    Pack p;
    if (size < sizeof p) return NOT_A_PACK;
    memcpy(&p, file, sizeof p);
    if (p.magic != SHELF_MAGIC || !memchr(p.topic, 0, sizeof p.topic)) return NOT_A_PACK;
    if (!signed_by_us(&p)) return "This pack was not made by us, so she did not take it.";
    if (p.packed != size - sizeof p || !whole(&p, file + sizeof p)) return CUT_SHORT;
    const char *why = shelf_put(&p, file + sizeof p);
    if (!why) printf("[update] she has %s %u\n", p.topic, (unsigned)p.number);
    return why;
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

static esp_err_t take_pack(httpd_req_t *req)
{
    phone_is_here();
    const size_t size = req->content_len;
    if (size < sizeof(Pack)) return refuse(req, NOT_A_PACK);
    if (size > sizeof(Pack) + SHELF_PACKED_MOST) return refuse(req, "This file is too big to be a pack.");
    uint8_t *file = heap_caps_malloc(size, MALLOC_CAP_SPIRAM);
    if (!file) return refuse(req, "She has no memory for it.");
    size_t got = 0;
    for (int slow = 0; got < size && slow < SLOW_MOST;) {
        const int n = httpd_req_recv(req, (char *)file + got, size - got);
        if (n == HTTPD_SOCK_ERR_TIMEOUT) { ++slow; continue; }
        if (n <= 0) break;
        got += n;
        slow = 0;
        phone_is_here();
    }
    const char *why = got < size ? CUT_SHORT : take_in(file, size);
    heap_caps_free(file);
    if (why) return refuse(req, why);
    atomic_store(&learned, true);
    return answer(req, "200 OK", "Done");
}

// What is on her shelf: a line for each pack with its topic, number and revision, and last how many more topics fit.
static esp_err_t tell_packs(httpd_req_t *req)
{
    phone_is_here();
    Placed *list = heap_caps_malloc(SHELF_MOST * sizeof *list, MALLOC_CAP_SPIRAM);
    char *words = heap_caps_malloc(SHELF_MOST * LINE_MOST, MALLOC_CAP_SPIRAM);
    esp_err_t err = ESP_FAIL;
    if (list && words) {
        const int count = shelf_list(list);
        int at = 0;
        for (int i = 0; i < count; ++i) at += snprintf(words + at, LINE_MOST, "%s %u %u\n", list[i].head.topic, (unsigned)list[i].head.number, (unsigned)list[i].head.revision);
        snprintf(words + at, LINE_MOST, "room %d\n", shelf_room(count));
        err = answer(req, "200 OK", words);
    }
    heap_caps_free(words);
    heap_caps_free(list);
    return err;
}

static esp_err_t remove_pack(httpd_req_t *req)  // the topic is all that is sent
{
    phone_is_here();
    char topic[sizeof((Pack *)0)->topic] = "";
    const size_t size = req->content_len;
    if (!size || size >= sizeof topic || httpd_req_recv(req, topic, size) != (int)size) return refuse(req, "She does not know which pack that is.");
    if (shelf_remove(topic) != ESP_OK) return refuse(req, "She could not take it off. Please try again.");
    printf("[update] %s is off the shelf\n", topic);
    return answer(req, "200 OK", "Done");
}

static esp_err_t finish(httpd_req_t *req)  // the phone has nothing more: she can be the toy again
{
    phone_is_here();
    const esp_err_t sent = answer(req, "200 OK", "Done");
    atomic_store(&done, true);
    return sent;
}

static esp_err_t send_page(httpd_req_t *req)
{
    phone_is_here();
    httpd_resp_set_type(req, "text/html");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_sendstr(req, page_html);
}

// Any other address leads to the toy's page. This is how a phone notices that there is a page to show.
static esp_err_t lead_to_page(httpd_req_t *req, httpd_err_code_t err)
{
    (void)err;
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
        {.uri = "/packs", .method = HTTP_GET, .handler = tell_packs},
        {.uri = "/pack", .method = HTTP_POST, .handler = take_pack},
        {.uri = "/remove", .method = HTTP_POST, .handler = remove_pack},
        {.uri = "/finish", .method = HTTP_POST, .handler = finish},
    };
    esp_err_t err = httpd_start(&server, &cfg);
    for (size_t i = 0; err == ESP_OK && i < sizeof places / sizeof *places; ++i) err = httpd_register_uri_handler(server, &places[i]);
    return err == ESP_OK ? httpd_register_err_handler(server, HTTPD_404_NOT_FOUND, lead_to_page) : err;
}
