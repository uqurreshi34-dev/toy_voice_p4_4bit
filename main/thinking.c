#include "thinking.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "brain.h"
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "packs.h"
#include "shelf.h"

#define REMEMBER_S 60         // a question is remembered this long, for an answer after the wake word
#define LETTERS_A_SECOND 15   // how fast she speaks; until she has her voice, the time it takes to read the answer
#define SURE_SLACK 0.02f  // the PC and the chip may round the last digits differently

extern const char check_txt[] asm("_binary_check_txt_start");
static brain_t *brain;  // in PSRAM: the fast memory is the ear's
static int last_pack = -1;  // the pack that came last

static uint32_t any(void *user) { (void)user; return esp_random(); }

// The packs from the phone. One that is not good is left out, and she does without it.
static void take_packs(void)
{
    Placed *list = heap_caps_malloc(SHELF_MOST * sizeof *list, MALLOC_CAP_SPIRAM);
    const int count = list ? shelf_list(list) : 0;
    uint32_t newest = 0;
    for (int i = 0; i < count; ++i) {
        const Pack *head = &list[i].head;
        char *text = heap_caps_malloc(head->size, MALLOC_CAP_SPIRAM);  // the brain reads it from there, for ever
        const int which = brain->packs;
        const char *wrong = text ? shelf_open(&list[i], text) : "no memory";
        if (!wrong) wrong = brain_add(brain, text, head->size);
        printf("[packs] %s %u: %s\n", head->topic, (unsigned)head->number, wrong ? wrong : "ready");
        if (wrong) {
            heap_caps_free(text);
        } else if (list[i].order > newest) {
            newest = list[i].order;
            last_pack = which;
        }
    }
    if (!count) printf("[packs] none: she has her own things\n");
    heap_caps_free(list);
}

const char *thinking_init(void)
{
    size_t size = 0;
    const char *wrong = packs_load("brain", NULL, 0, &size);
    if (wrong) return wrong;
    brain = heap_caps_calloc(1, sizeof *brain, MALLOC_CAP_SPIRAM);
    uint8_t *own = heap_caps_aligned_alloc(16, size, MALLOC_CAP_SPIRAM);
    if (!brain || !own) return "no memory for the brain";
    const brain_host_t host = {.random = any};
    wrong = packs_load("brain", own, size, &size);
    if (!wrong) wrong = brain_open(brain, own, size, &host);
    if (!wrong) take_packs();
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

void thinking_learned(char *to, size_t size) { brain_invite(brain, last_pack, to, size); }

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
