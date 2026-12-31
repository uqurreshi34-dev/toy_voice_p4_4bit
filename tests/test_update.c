// New words from a phone, on a PC: the toy's own code (update/main/receive.c, main/words.c, main/packs.c, main/brain.c) with a flash
// that can lose its power at any byte. Built and run by tests/test_update.py, with updates made there.
#include <assert.h>
#include <setjmp.h>
#include <stdio.h>
#include "../update/main/receive.c"

enum { OUR_OWN, FIRST, SECOND, THIRD, STRANGER, OTHER_TOY, FILES };
#define BLOCK 4096
#define ERASE_COST 64  // moments at which the power can go while one block is erased

static uint8_t flash[16 << 20], *content[FILES];
static size_t length[FILES];
static esp_partition_t parts[3];  // packs, words_a, words_b: from partitions.csv
static jmp_buf dark;
static long power = -1;  // so many bytes until it goes, -1: it stays

static uint32_t dice(void) { static uint32_t x = 7; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return x; }
static bool power_goes(void) { return power >= 0 && power-- == 0; }

const esp_partition_t *esp_partition_find_first(int type, int subtype, const char *label)
{
    (void)type, (void)subtype;
    for (int i = 0; i < 3; ++i) if (!strcmp(parts[i].label, label)) return &parts[i];
    return NULL;
}
esp_err_t esp_partition_read(const esp_partition_t *p, size_t at, void *to, size_t size)
{
    if (at > p->size || size > p->size - at) return ESP_ERR_INVALID_SIZE;
    memcpy(to, flash + p->address + at, size);
    return ESP_OK;
}
esp_err_t esp_partition_write(const esp_partition_t *p, size_t at, const void *from, size_t size)
{
    assert(p != parts);  // what the toy was made with is never written
    if (at > p->size || size > p->size - at) return ESP_ERR_INVALID_SIZE;
    uint8_t *to = flash + p->address + at;
    for (size_t i = 0; i < size; ++i) {
        const uint8_t byte = ((const uint8_t *)from)[i];
        if (power_goes()) { to[i] &= byte | dice(); longjmp(dark, 1); }  // half written
        to[i] &= byte;
    }
    return ESP_OK;
}
esp_err_t esp_partition_erase_range(const esp_partition_t *p, size_t at, size_t size)
{
    assert(p != parts && at % BLOCK == 0 && size % BLOCK == 0 && at + size <= p->size);
    for (uint8_t *to = flash + p->address + at, *end = to + size; to < end; to += BLOCK) {
        for (int i = 0; i < ERASE_COST; ++i) if (power_goes()) {
            for (int k = 0; k < BLOCK; ++k) to[k] |= dice();
            longjmp(dark, 1);
        }
        memset(to, 0xff, BLOCK);
    }
    return ESP_OK;
}

static const uint8_t *body;
static size_t body_size, body_at;
static char said[300];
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
static bool send_bytes(const uint8_t *data, size_t size, size_t promised)
{
    httpd_req_t request = {"/update", promised};
    body = data, body_size = size, body_at = 0, status = 0;
    atomic_store(&done, false);
    take_update(&request);
    assert((status == 200) == receive_done());
    return status == 200;
}
static bool send(int which) { return send_bytes(content[which], length[which], length[which]); }

// The toy starts: which update does it use, and does its brain work?
static uint32_t start_toy(void)
{
    static brain_t brain;
    uint32_t number = 99;
    const char *wrong = words_open(&brain, NULL, &number, -1, NULL);
    if (wrong) { fprintf(stderr, "the toy does not start: %s\n", wrong); abort(); }
    assert(strlen(brain_hear(&brain, "tell me a joke").reply) > 10);
    free((void *)brain.p);
    return number;
}
static void refused(const char *what, bool taken, uint32_t still)
{
    fprintf(stderr, "%s: %s\n", what, said);
    assert(!taken && start_toy() == still);
}
static void flip(int slot, size_t at) { flash[parts[1 + slot].address + at] ^= 4; }

int main(int count, char **args)  // packs.bin, its place and size, those of words_a and words_b, then the updates
{
    static const char *const LABELS[] = {"packs", "words_a", "words_b"};
    assert(count == 8 + FILES - 1);
    for (int i = 0; i < 3; ++i) parts[i] = (esp_partition_t){LABELS[i], strtoul(args[2 + 2 * i], NULL, 0), strtoul(args[3 + 2 * i], NULL, 0)};
    for (int i = 0; i < FILES; ++i) {
        FILE *file = fopen(args[i ? 7 + i : 1], "rb");
        assert(file);
        fseek(file, 0, SEEK_END);
        length[i] = ftell(file);
        rewind(file);
        content[i] = malloc(length[i]);
        assert(content[i] && fread(content[i], 1, length[i], file) == length[i]);
        fclose(file);
    }
    memset(flash, 0xff, sizeof flash);
    assert(length[OUR_OWN] <= parts[0].size);
    memcpy(flash + parts[0].address, content[OUR_OWN], length[OUR_OWN]);
    if (!freopen("/dev/null", "w", stdout)) return 1;  // the toy's own messages

    assert(start_toy() == 0);
    refused("a stranger's", send(STRANGER), 0);
    refused("ours, for another toy", send(OTHER_TOY), 0);
    refused("some text", send_bytes((const uint8_t *)"hello", 5, 5), 0);
    refused("the connection is lost", send_bytes(content[FIRST], length[FIRST] - 100, length[FIRST]), 0);
    refused("cut short", send_bytes(content[FIRST], length[FIRST] - 100, length[FIRST] - 100), 0);
    uint8_t *big = calloc(1, 1 << 20);
    refused("too big", send_bytes(big, 1 << 20, 1 << 20), 0);
    free(big);
    int bits = 0;
    for (size_t i = 0; i < length[FIRST]; i += i < sizeof(Words) + 8 ? 1 : 197) for (int k = 0; k < 8; ++k, ++bits) {
        content[FIRST][i] ^= 1 << k;
        assert(!send(FIRST));
        content[FIRST][i] ^= 1 << k;
    }
    assert(start_toy() == 0);
    fprintf(stderr, "one bit wrong, %d times: all refused\n", bits);

    assert(send(SECOND) && start_toy() == 2);
    refused("the same again", send(SECOND), 2);
    refused("an older one", send(FIRST), 2);

    static uint8_t before[sizeof flash];
    memcpy(before, flash, sizeof flash);
    power = 1L << 40;
    assert(send(THIRD) && start_toy() == 3);
    const long whole = (1L << 40) - power;
    int cuts = 0;
    for (volatile long at = 0; at < whole; at += at < 200 || at > whole - 160 ? 1 : 997, ++cuts) {
        memcpy(flash + parts[1].address, before + parts[1].address, parts[1].size);
        memcpy(flash + parts[2].address, before + parts[2].address, parts[2].size);
        power = at;
        if (!setjmp(dark)) send(THIRD);
        power = -1;
        const uint32_t now = start_toy();
        assert(now == 2 || now == 3);
        assert(now == 3 || (send(THIRD) && start_toy() == 3));
    }
    fprintf(stderr, "the power goes at %d moments: she always starts with whole words, and can be taught again\n", cuts);

    Words newest;
    const int slot = words_newest(&newest);
    flip(slot, WORDS_FIRST + 1000);
    assert(start_toy() == 2);
    flip(1 - slot, WORDS_FIRST + 1000);
    assert(start_toy() == 0);
    fprintf(stderr, "damaged later: back to the update before, then to what she was made with\nALL OK\n");
    return 0;
}
