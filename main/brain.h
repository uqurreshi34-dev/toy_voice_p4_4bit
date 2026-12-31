/* The toy's brain: words in, a reply out. Rules -> BERT-tiny -> router -> reply.
   Plain C, no memory allocation, no files, no network. Everything it knows is in the pack. */
#ifndef BRAIN_H
#define BRAIN_H
#include <stddef.h>
#include <stdint.h>

#define BRAIN_MAX_WORDS 48      /* longer sentences are cut */
#define BRAIN_MAX_TOKENS 32
#define BRAIN_MAX_DIM 256
#define BRAIN_MAX_INTENTS 64
#define BRAIN_MAX_SETS 80       /* intents + the engine's own lines */
#define BRAIN_MAX_PROG 256      /* steps in one rule */
#define BRAIN_REPLY 1024

typedef enum { BRAIN_BY_NONE, BRAIN_BY_RULE, BRAIN_BY_FACT, BRAIN_BY_MODEL, BRAIN_BY_GAME } brain_by_t;
typedef enum { BRAIN_SPEAK, BRAIN_STOP, BRAIN_QUIET } brain_act_t;      /* say the reply, stop talking, or say nothing */

typedef struct { int year, month, day, weekday, hour, minute; } brain_clock_t;   /* month 1-12, weekday 0 = Sunday */

typedef struct {                /* what the engine asks of the toy; any may be NULL */
    uint32_t (*random)(void *user);
    int (*clock)(void *user, brain_clock_t *now);                       /* 0 = the time is not known */
    int (*volume)(void *user, int change);                              /* +1 or -1; 0 = already at the end */
    void *user;
} brain_host_t;

typedef struct {
    brain_act_t act;
    brain_by_t by;              /* which part decided */
    const char *intent;         /* what it understood, or NULL when it asked again */
    const char *guess;          /* the model's first choice, when it ran */
    float sure;                 /* 0 to 1 */
    const char *reply;          /* stays valid until the next call */
    int asks;                   /* she has just asked the child something: an answer may come without the wake word */
    int worried;                /* and it was 'are you okay?': take any answer */
} brain_result_t;

typedef struct {
    const uint8_t *p; uint32_t size;
    struct { const uint8_t *at; uint32_t len; } sec[20];
    brain_host_t host;
    uint32_t seed, used[BRAIN_MAX_SETS], riddles_used;
    uint32_t fresh[BRAIN_MAX_SETS];                                      /* lines that came with the last update: they are said first */
    uint8_t next[BRAIN_MAX_SETS], next_riddle;                           /* already chosen for the next time (brain_next): which one + 1, 0 = not yet */
    int open, worried;          /* listening without the wake word; the last question was 'are you okay?' */
    int ask, riddle, unsure;    /* the intent just offered, the riddle being played, how often it was unsure in a row */
    const char *w[BRAIN_MAX_WORDS]; int nw;
    char text[640], out[BRAIN_REPLY], last[BRAIN_REPLY];
    float x[BRAIN_MAX_TOKENS][BRAIN_MAX_DIM], q[BRAIN_MAX_TOKENS][BRAIN_MAX_DIM], k[BRAIN_MAX_TOKENS][BRAIN_MAX_DIM], v[BRAIN_MAX_TOKENS][BRAIN_MAX_DIM];
    float wide[BRAIN_MAX_DIM * 4], prob[BRAIN_MAX_INTENTS];
} brain_t;

/* NULL when the pack is good, otherwise what is wrong with it. The pack must be 4-byte aligned and stay in place. */
const char *brain_open(brain_t *b, const void *pack, size_t size, const brain_host_t *host);
brain_result_t brain_hear(brain_t *b, const char *said);
/* The same, for speech without the wake word after she asked something. BRAIN_QUIET, and nothing changed, when it does
   not fit as an answer: it was the television, or someone else. */
brain_result_t brain_hear_answer(brain_t *b, const char *said);
/* What she will say when she is next asked for a riddle, a joke, a story ...: chosen now, so that the toy can get it ready.
   Nothing is said and the talk does not change. which: 0, 1, 2 ...; 0 is returned when there are no more. */
int brain_next(brain_t *b, int which, char *to, size_t size);
void brain_forget(brain_t *b);                                          /* what was being asked: a new talk begins */
const char *brain_info(const brain_t *b, const char *key);              /* a line of pack.txt, or NULL */
#endif
