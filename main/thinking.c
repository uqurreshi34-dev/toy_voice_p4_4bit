#include "thinking.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "brain.h"
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "words.h"

#define REMEMBER_S 60         // a question is remembered this long, for an answer after the wake word
#define LETTERS_A_SECOND 15   // how fast she speaks; until she has her voice, the time it takes to read the answer
#define SURE_SLACK 0.02f  // the PC and the chip may round the last digits differently

extern const char check_txt[] asm("_binary_check_txt_start");
static brain_t *brain;  // in PSRAM: the fast memory is the ear's

static uint32_t any(void *user) { (void)user; return esp_random(); }

const char *thinking_init(void)
{
    brain = heap_caps_calloc(1, sizeof *brain, MALLOC_CAP_SPIRAM);
    if (!brain) return "no memory for the brain";
    const brain_host_t host = {.random = any};
    uint32_t update = 0;
    const char *wrong = words_open(brain, &host, &update, -1, NULL);
    if (!wrong) printf("[words] %s %u\n", update ? "update" : "as the toy was made, update", (unsigned)update);
    return wrong;
}

void thinking_check(void)  // each line: sentence <tab> understood <tab> first choice <tab> how sure, as on the PC
{
    static char line[640];
    int n = 0, same = 0;
    int64_t all = 0, slowest = 0;
    for (const char *p = check_txt; *p;) {
        const size_t l = strcspn(p, "\r\n");
        if (l && l < sizeof line) {
            memcpy(line, p, l);
            line[l] = 0;
            char *intent = strchr(line, '\t'), *guess = intent ? strchr(intent + 1, '\t') : NULL, *sure = guess ? strchr(guess + 1, '\t') : NULL;
            if (sure) {
                *intent++ = *guess++ = *sure++ = 0;
                brain_forget(brain);
                const int64_t t0 = esp_timer_get_time();
                const brain_result_t r = brain_hear(brain, line);
                const int64_t took = esp_timer_get_time() - t0;
                all += took;
                if (took > slowest) slowest = took;
                ++n;
                if (!strcmp(r.intent ? r.intent : "-", intent) && !strcmp(r.guess ? r.guess : "-", guess) && fabsf(r.sure - strtof(sure, NULL)) <= SURE_SLACK) ++same;
                else printf("  differs from the PC: %s\n", line);
            }
        }
        p += l;
        p += strspn(p, "\r\n");
    }
    brain_forget(brain);
    if (n) printf("BRAIN CHECK: %d of %d answers the same as on the PC, %.0f ms on average, %.0f ms at most\n", same, n, all / 1000.0 / n, slowest / 1000.0);
}

const char *thinking_name(void) { return brain_info(brain, "toy_name"); }

void thinking_learned(char *to, size_t size)  // fresh is a list such as: joke 16, fun_fact 31
{
    const char *fresh = brain_info(brain, "fresh");
    size_t at = 0;
    if (size) *to = 0;
    for (const char *p = fresh; p && *p; p = strchr(p, ','), p = p ? p + 1 : NULL) {
        p += strspn(p, " ");
        const int letters = (int)strcspn(p, " ,");
        const int more = snprintf(to + at, size - at, "%sa %.*s", at ? " or " : "", letters, p);
        if (more < 0 || (size_t)more >= size - at) {  // no room for this one: what fits is enough
            to[at] = 0;
            break;
        }
        at += more;
    }
    for (char *c = to; *c; ++c) if (*c == '_') *c = ' ';
}

static const char *reply;
const char *thinking_reply(void) { return reply; }
bool thinking_next(int which, char *to, size_t size) { return brain_next(brain, which, to, size); }

double thinking_speed(void)  // voice_speeds is a list such as: slow 0.8, medium 0.9
{
    const char *name = brain_info(brain, "voice_speed"), *all = brain_info(brain, "voice_speeds");
    const size_t n = name ? strlen(name) : 0;
    for (const char *p = all; n && p; p = strchr(p, ','), p = p ? p + 1 : NULL) {
        p += strspn(p, " ");
        if (strncmp(p, name, n) || p[n] != ' ') continue;
        const double speed = strtod(p + n, NULL);
        if (speed >= 0.5 && speed <= 2.0) return speed;
    }
    return 1.0;
}

static bool worried;  // she asked whether the child is okay
bool thinking_worried(void) { return worried; }

int thinking_answer(const char *said, bool answer, bool far)
{
    static int64_t last;
    reply = NULL;
    const int64_t t0 = esp_timer_get_time();
    if (last && t0 - last > REMEMBER_S * 1000000LL) brain_forget(brain);  // that talk is over
    if (answer && far && !worried) {
        printf("  (too quiet to be the child: ignored)\n");
        return THINKING_IGNORED;
    }
    const brain_result_t r = answer ? brain_hear_answer(brain, said) : brain_hear(brain, said);
    const double ms = (esp_timer_get_time() - t0) / 1000.0;
    if (r.act == BRAIN_QUIET) {
        printf("  (%s)\n", answer ? "not an answer to her question: ignored" : "she says nothing");
        return answer ? THINKING_IGNORED : 0;
    }
    last = t0;
    if (r.act != BRAIN_STOP) reply = r.reply;
    worried = r.worried;
    printf("  %s: %s\n", thinking_name(), r.act == BRAIN_STOP ? "(stops talking)" : r.reply);
    printf("  brain: %s, %.0f%% sure, %.0f ms\n", r.intent ? r.intent : r.guess ? r.guess : "nothing", 100 * r.sure, ms);
    return r.asks ? (int)(strlen(r.reply) * 1000 / LETTERS_A_SECOND) : 0;
}
