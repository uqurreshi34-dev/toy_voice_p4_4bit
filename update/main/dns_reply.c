#include "dns_reply.h"
#include <string.h>

enum { HEADER = 12, LABEL_MOST = 63, NAME_MOST = 255, TYPE_A = 1, CLASS_IN = 1, ANSWER = 16 };

size_t dns_reply(const uint8_t *ask, size_t ask_len, uint32_t ip, uint8_t *out, size_t out_len)
{
    if (ask_len < HEADER) return 0;
    const int is_answer = ask[2] & 0x80, kind = ask[2] & 0x78, questions = ask[4] << 8 | ask[5];
    if (is_answer || kind || questions != 1) return 0;

    size_t at = HEADER;
    while (at < ask_len && ask[at]) {
        if (ask[at] > LABEL_MOST) return 0;
        at += 1 + ask[at];
        if (at - HEADER > NAME_MOST) return 0;
    }
    const size_t end = at + 5;   // the name's closing zero, then two bytes of type and two of class
    if (end > ask_len) return 0;
    const int type = ask[at + 1] << 8 | ask[at + 2], class = ask[at + 3] << 8 | ask[at + 4];
    const int known = type == TYPE_A && class == CLASS_IN;
    const size_t len = end + (known ? ANSWER : 0);
    if (len > out_len) return 0;

    memcpy(out, ask, end);
    out[2] = 0x84 | (ask[2] & 0x01);   // an answer, from the one who knows
    out[3] = 0;
    memset(out + 6, 0, 6);
    if (known) {
        static const uint8_t start[ANSWER - 4] = {0xC0, HEADER, 0, TYPE_A, 0, CLASS_IN, 0, 0, 0, 0, 0, 4};   // not to be remembered
        out[7] = 1;
        memcpy(out + end, start, sizeof start);
        memcpy(out + end + sizeof start, &ip, 4);
    }
    return len;
}
