// Packs from the phone, on a PC: the toy's own code (update/main/receive.c, main/shelf.c, main/topic.c, main/packs.c, main/brain.c) with
// a flash that can lose its power at any byte. Built and run by tests/test_shelf.py, with packs made there.
#include <assert.h>
#include <setjmp.h>
#include <stdio.h>
#include "../main/shelf.c"
#include "../update/main/receive.c"
#include "brain.h"

enum { DINOSAURS_1, DINOSAURS_2, DINOSAURS_2_AGAIN, CATS_1, STRANGER, NO_PACK, MANY };  // from MANY on: one more than the shelf has room for
#define BLOCK 4096
#define ERASE_COST 64  // moments at which the power can go while one block is erased
#define FILES 64

static uint8_t flash[SHELF_MOST * BLOCK], *content[FILES], *own;
static size_t length[FILES], own_size;
static int files;
static const esp_partition_t shelf_part = {"shelf", 0, sizeof flash};
static jmp_buf dark;
static long power = -1;  // so many bytes until it goes, -1: it stays

static uint32_t dice(void) { static uint32_t x = 7; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return x; }
static uint32_t any(void *user) { (void)user; return dice(); }
static bool power_goes(void) { return power >= 0 && power-- == 0; }

const esp_partition_t *esp_partition_find_first(int type, int subtype, const char *label)
{
    (void)type, (void)subtype;
    return strcmp(label, "shelf") ? NULL : &shelf_part;
}
esp_err_t esp_partition_read(const esp_partition_t *p, size_t at, void *to, size_t size)
{
    if (at > p->size || size > p->size - at) return ESP_ERR_INVALID_SIZE;
    memcpy(to, flash + at, size);
    return ESP_OK;
}
esp_err_t esp_partition_write(const esp_partition_t *p, size_t at, const void *from, size_t size)
{
    if (at > p->size || size > p->size - at) return ESP_ERR_INVALID_SIZE;
    for (size_t i = 0; i < size; ++i) {
        const uint8_t byte = ((const uint8_t *)from)[i];
        if (power_goes()) { flash[at + i] &= byte | dice(); longjmp(dark, 1); }  // half written
        flash[at + i] &= byte;
    }
    return ESP_OK;
}
esp_err_t esp_partition_erase_range(const esp_partition_t *p, size_t at, size_t size)
{
    assert(at % BLOCK == 0 && size == BLOCK && at + size <= p->size);
    for (int i = 0; i < ERASE_COST; ++i) if (power_goes()) {
        for (int k = 0; k < BLOCK; ++k) flash[at + k] |= dice();
        longjmp(dark, 1);
    }
    memset(flash + at, 0xff, BLOCK);
    return ESP_OK;
}

static const uint8_t *body;
static size_t body_size, body_at;
static char said[800];
static int status;
int64_t esp_timer_get_time(void) { return 1; }
uint32_t hotspot_address(void) { return 0; }
int httpd_req_recv(httpd_req_t *r, char *to, size_t size)
{
    (void)r;
    if (body_at == body_size) return HTTPD_SOCK_ERR_TIMEOUT;
    if (size > 1460) size = 1460;
    if (size > body_size - body_at) size = body_size - body_at;
    memcpy(to, body + body_at, size);
    body_at += size;
    return size;
}
esp_err_t httpd_resp_set_status(httpd_req_t *r, const char *s) { (void)r; status = atoi(s); return ESP_OK; }
esp_err_t httpd_resp_sendstr(httpd_req_t *r, const char *s) { (void)r; snprintf(said, sizeof said, "%s", s); return ESP_OK; }
esp_err_t httpd_resp_set_type(httpd_req_t *r, const char *s) { (void)r, (void)s; return ESP_OK; }
esp_err_t httpd_resp_set_hdr(httpd_req_t *r, const char *a, const char *b) { (void)r, (void)a, (void)b; return ESP_OK; }
esp_err_t httpd_resp_send(httpd_req_t *r, const char *s, int n) { (void)r, (void)s, (void)n; return ESP_OK; }
esp_err_t httpd_req_get_hdr_value_str(httpd_req_t *r, const char *a, char *b, size_t n) { (void)r, (void)a, (void)b, (void)n; return ESP_OK; }
esp_err_t httpd_start(httpd_handle_t *h, const httpd_config_t *c) { (void)h, (void)c; return ESP_OK; }
esp_err_t httpd_stop(httpd_handle_t h) { (void)h; return ESP_OK; }
esp_err_t httpd_register_uri_handler(httpd_handle_t h, const httpd_uri_t *u) { (void)h, (void)u; return ESP_OK; }
esp_err_t httpd_register_err_handler(httpd_handle_t h, int e, esp_err_t (*f)(httpd_req_t *, httpd_err_code_t)) { (void)h, (void)e, (void)f; return ESP_OK; }

// size: how much arrives; promised: how much the phone said it would send
static bool post(esp_err_t (*to)(httpd_req_t *), const void *data, size_t size, size_t promised)
{
    httpd_req_t request = {"/", promised};
    body = data, body_size = size, body_at = 0, status = 0;
    to(&request);
    return status == 200;
}
static bool send(int which) { return post(take_pack, content[which], length[which], length[which]); }
static bool take_off(const char *topic) { return post(remove_pack, topic, strlen(topic), strlen(topic)); }

static bool is_in(const char *pack, size_t size, const char *line)
{
    for (size_t at = 0; at < size; at += strlen(pack + at) + 1) if (!strcmp(pack + at, line)) return true;
    return false;
}

// The toy starts, and her brain takes what is on the shelf. Returns how many packs; number: of the dinosaurs, 0 for none
static int start_toy(int *number, int *revision)
{
    static brain_t brain;
    static Placed list[SHELF_MOST];
    static char text[SHELF_MOST][SHELF_SIZE_MOST];
    const brain_host_t host = {.random = any};
    assert(!brain_open(&brain, own, own_size, &host));
    const int count = shelf_list(list);
    *number = 0;
    int dinosaurs = -1;
    for (int i = 0; i < count; ++i) {
        const char *wrong = shelf_open(&list[i], text[i]);
        if (!wrong) wrong = brain_add(&brain, text[i], list[i].head.size);
        if (wrong) continue;
        if (!strcmp(list[i].head.topic, "dinosaurs")) dinosaurs = i, *number = list[i].head.number, *revision = list[i].head.revision;
    }
    assert(strlen(brain_hear(&brain, "tell me a joke").reply) > 10);
    const char *joke = brain_hear(&brain, "tell me a dinosaur joke").reply;
    assert(dinosaurs < 0 || is_in(text[dinosaurs], list[dinosaurs].head.size, joke));
    return count;
}
static void expect(int packs, int number, int revision)
{
    int n, r = 0;
    const int count = start_toy(&n, &r);
    if (count != packs || n != number || (number && r != revision)) { fprintf(stderr, "%d packs, dinosaurs %d.%d instead of %d, %d.%d\n", count, n, r, packs, number, revision); abort(); }
}
static void refused(const char *what, bool taken) { fprintf(stderr, "%s: %s\n", what, said); assert(!taken); }

// The power goes at every moment of this. Before and after, and never anything else, is what she has.
static int lose_power(bool (*what)(void), int before, int after)
{
    static uint8_t was[sizeof flash];
    memcpy(was, flash, sizeof flash);
    power = 1L << 40;
    assert(what());
    const long whole_way = (1L << 40) - power;
    int cuts = 0;
    for (volatile long at = 0; at < whole_way; ++at, ++cuts) {
        memcpy(flash, was, sizeof flash);
        power = at;
        if (!setjmp(dark)) what();
        power = -1;
        int number, revision, packs = start_toy(&number, &revision);
        assert((number == before || number == after) && packs == 1 + (number > 0));
        assert(what());
        packs = start_toy(&number, &revision);
        assert(number == after && packs == 1 + (after > 0));
        static Placed list[SHELF_MOST];
        int kept = 0;
        for (int place = 0; place < SHELF_MOST; ++place) kept += look(&shelf_part, place, list);
        assert(kept == packs);  // and no old one is left behind
    }
    power = -1;
    return cuts;
}
static bool swap(void) { return send(DINOSAURS_2); }
static bool back(void) { return send(DINOSAURS_1); }
static bool off(void) { return take_off("dinosaurs"); }

static uint8_t *load(const char *name, size_t *size)
{
    FILE *file = fopen(name, "rb");
    assert(file && !fseek(file, 0, SEEK_END));
    *size = ftell(file);
    rewind(file);
    uint8_t *data = malloc(*size + 1);
    assert(data && fread(data, 1, *size, file) == *size);
    fclose(file);
    return data;
}

int main(int count, char **args)  // the brain pack, then the packs in the order above
{
    own = load(args[1], &own_size);
    for (files = 0; files < count - 2; ++files) content[files] = load(args[2 + files], &length[files]);
    assert(files == MANY + SHELF_MOST);
    memset(flash, 0xff, sizeof flash);
    if (!freopen("/dev/null", "w", stdout)) return 1;  // the toy's own messages

    expect(0, 0, 0);
    post(tell_packs, "", 0, 0);
    assert(!strcmp(said, "room 23\n"));
    refused("a stranger's", send(STRANGER));
    refused("ours, but not a pack inside", send(NO_PACK));
    refused("some text", post(take_pack, "hello", 5, 5));
    refused("the connection is lost", post(take_pack, content[CATS_1], length[CATS_1] - 100, length[CATS_1]));
    refused("cut short", post(take_pack, content[CATS_1], length[CATS_1] - 100, length[CATS_1] - 100));
    refused("too big", post(take_pack, flash, 1 << 20, 1 << 20));
    assert(!receive_learned());
    int bits = 0;
    for (size_t i = 0; i < length[CATS_1]; i += i < sizeof(Pack) + 8 ? 1 : 29) for (int k = 0; k < 8; ++k, ++bits) {
        content[CATS_1][i] ^= 1 << k;
        assert(!send(CATS_1));
        content[CATS_1][i] ^= 1 << k;
    }
    expect(0, 0, 0);
    fprintf(stderr, "one bit wrong, %d times: all refused\n", bits);

    assert(send(CATS_1) && receive_learned());
    expect(1, 0, 0);
    int cuts = lose_power(back, 0, 1);
    cuts += lose_power(swap, 1, 2);
    cuts += lose_power(back, 2, 1);
    assert(send(DINOSAURS_2));
    cuts += lose_power(off, 2, 0);
    fprintf(stderr, "the power goes at %d moments of a new pack, 1 to 2, 2 to 1, and off: never half a pack, and the cats stay\n", cuts);

    assert(send(DINOSAURS_2));
    static uint8_t was[sizeof flash];
    memcpy(was, flash, sizeof flash);
    assert(send(DINOSAURS_2) && !memcmp(was, flash, sizeof flash));
    fprintf(stderr, "the same pack again: fine, and nothing is written\n");
    assert(send(DINOSAURS_2_AGAIN));
    expect(2, 2, 2);
    refused("an old copy of the same pack", send(DINOSAURS_2));
    expect(2, 2, 2);
    post(tell_packs, "", 0, 0);
    assert(strstr(said, "cats 1 1\n") && strstr(said, "dinosaurs 2 2\n") && strstr(said, "room 21\n"));

    for (int i = 0; i < SHELF_MOST - 1 - 2; ++i) assert(send(MANY + i));
    expect(SHELF_MOST - 1, 2, 2);
    refused("one topic too many", send(files - 1));
    assert(send(DINOSAURS_1) && send(CATS_1));
    expect(SHELF_MOST - 1, 1, 1);
    for (int i = 0; i < 480; ++i) assert(send(i & 1 ? DINOSAURS_1 : DINOSAURS_2));
    expect(SHELF_MOST - 1, 1, 1);
    fprintf(stderr, "%d topics at once; another number of one of them still fits\n", SHELF_MOST - 1);
    assert(take_off("cats") && send(files - 1));
    expect(SHELF_MOST - 1, 1, 1);
    assert(!post(remove_pack, "", 0, 0) && !take_off("a very long name indeed") && take_off("nothing"));

    // Damaged later, by age: she does without that pack, and can be given it again
    static Placed list[SHELF_MOST];
    const int all = shelf_list(list);
    for (int i = 0; i < all; ++i) if (!strcmp(list[i].head.topic, "dinosaurs")) flash[list[i].place * BLOCK + SHELF_FIRST + 300] ^= 4;
    int number, revision;
    start_toy(&number, &revision);
    assert(number == 0);
    assert(send(DINOSAURS_2));
    expect(SHELF_MOST - 1, 2, 1);
    assert(!receive_done() && post(finish, "", 0, 0) && receive_done());
    fprintf(stderr, "damaged later: she does without that pack, and takes it again\nALL OK\n");
    return 0;
}
