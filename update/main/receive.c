#include "receive.h"
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_timer.h"
#include "mbedtls/ecdsa.h"
#include "mbedtls/sha256.h"
#include "shelf.h"

#define KEY_SIZE 65          // a point on P-256: 4, x, y
#define NUMBER_SIZE 32       // r and s of a signature
#define LINE_MOST 32         // a topic of 15 letters and two numbers
#define MESSAGE_MOST (sizeof(Pack) + SHELF_PACKED_MOST)
#define ANSWER_MOST (SHELF_MOST * LINE_MOST)
#define NOT_A_PACK "This is not a pack for the toy."
#define CUT_SHORT "The pack did not arrive whole. Please send it again."

_Static_assert(MESSAGE_MOST <= UINT16_MAX && ANSWER_MOST <= UINT16_MAX, "sizes are sent as 2 bytes");

extern const uint8_t key[] asm("_binary_update_key_bin_start"), key_end[] asm("_binary_update_key_bin_end");

static atomic_bool done, learned;
static _Atomic int64_t last_us;
static uint8_t message[MESSAGE_MOST];      // what the app is sending, as far as it has come
static size_t message_size, message_got;
static uint8_t message_asks;
static char words[ANSWER_MOST];            // her last answer
static size_t words_size;
static uint8_t words_say;

bool receive_done(void) { return atomic_load(&done); }
bool receive_learned(void) { return atomic_load(&learned); }
int64_t receive_last_us(void) { return atomic_load(&last_us); }
void receive_forget(void) { message_asks = 0, message_got = message_size = words_size = 0; }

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

static size_t number(const uint8_t *at) { return at[0] | at[1] << 8; }
static void put_number(uint8_t *at, size_t n) { at[0] = n & 0xff, at[1] = n >> 8; }

// The piece of her answer that begins at from
static size_t tell(size_t from, uint8_t *answer)
{
    size_t size = from < words_size ? words_size - from : 0;
    if (size > PIECE_MOST - PIECE_HEAD) size = PIECE_MOST - PIECE_HEAD;
    answer[0] = words_say;
    put_number(answer + 1, words_size);
    put_number(answer + 3, from);
    if (size) memcpy(answer + PIECE_HEAD, words + from, size);
    return PIECE_HEAD + size;
}

static size_t say(uint8_t how, const char *what, uint8_t *answer)
{
    words_say = how;
    words_size = snprintf(words, sizeof words, "%s", what);
    return tell(0, answer);
}

static size_t refuse(const char *why, uint8_t *answer)
{
    printf("[update] refused: %s\n", why);
    receive_forget();
    return say(SAYS_NO, why, answer);
}

static size_t tell_packs(uint8_t *answer)
{
    static Placed list[SHELF_MOST];
    const int count = shelf_list(list);
    size_t at = 0;
    for (int i = 0; i < count; ++i)
        at += snprintf(words + at, LINE_MOST, "%s %u %u\n", list[i].head.topic, (unsigned)list[i].head.number, (unsigned)list[i].head.revision);
    at += snprintf(words + at, LINE_MOST, "room %d\n", shelf_room(count));
    words_say = SAYS_YES, words_size = at;
    return tell(0, answer);
}

static size_t remove_pack(uint8_t *answer)
{
    char topic[sizeof((Pack *)0)->topic] = "";
    if (!message_size || message_size >= sizeof topic) return refuse("She does not know which pack that is.", answer);
    memcpy(topic, message, message_size);
    if (shelf_remove(topic) != ESP_OK) return refuse("She could not take it off. Please try again.", answer);
    printf("[update] %s is off the shelf\n", topic);
    return say(SAYS_YES, "", answer);
}

static size_t take_pack(uint8_t *answer)
{
    const char *why = take_in(message, message_size);
    if (why) return refuse(why, answer);
    atomic_store(&learned, true);
    return say(SAYS_YES, "", answer);
}

static size_t finish(uint8_t *answer)
{
    atomic_store(&done, true);
    return say(SAYS_YES, "", answer);
}

// The whole message is here
static size_t do_it(uint8_t *answer)
{
    const uint8_t asks = message_asks;
    message_asks = 0;  // once
    switch (asks) {
    case ASK_PACKS: return tell_packs(answer);
    case ASK_TAKE: return take_pack(answer);
    case ASK_REMOVE: return remove_pack(answer);
    case ASK_FINISH: return finish(answer);
    default: return refuse("She does not understand this app. Please update it.", answer);
    }
}

size_t receive(const uint8_t *piece, size_t size, uint8_t *answer)
{
    atomic_store(&last_us, esp_timer_get_time());
    if (size < PIECE_HEAD || size > PIECE_MOST) return refuse(CUT_SHORT, answer);
    const uint8_t asks = piece[0];
    const size_t whole_size = number(piece + 1), from = number(piece + 3);
    piece += PIECE_HEAD, size -= PIECE_HEAD;
    if (asks == ASK_MORE) return tell(from, answer);

    if (!from) {  // a new message
        if (whole_size > sizeof message) return refuse("This file is too big to be a pack.", answer);
        message_asks = asks, message_size = whole_size, message_got = 0;
    }
    if (asks != message_asks || whole_size != message_size || from != message_got || size > message_size - message_got)
        return refuse(CUT_SHORT, answer);
    memcpy(message + message_got, piece, size);
    message_got += size;
    if (message_got == message_size) return do_it(answer);
    if (!size) return refuse(CUT_SHORT, answer);
    return say(SAYS_GO_ON, "", answer);
}
