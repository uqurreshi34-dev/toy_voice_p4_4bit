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
#define BRAIN_MAX_PACKS 24       /* topics she knows beside her own things: a bit each */
#define BRAIN_MAX_LINES 4096     /* everything she can say: her own lines and those of the packs */

typedef enum { BRAIN_BY_NONE, BRAIN_BY_RULE, BRAIN_BY_FACT, BRAIN_BY_MODEL } brain_by_t;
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
    uint32_t seed;
    uint32_t used[BRAIN_MAX_LINES / 32], of[BRAIN_MAX_LINES / 32];       /* a bit for each line: said before; fits what was asked for */
    uint16_t next[BRAIN_MAX_SETS];                                       /* already chosen for the next time (brain_next): which one + 1, 0 = not yet */
    struct { const char *says, *about, *heard; } pack[BRAIN_MAX_PACKS]; int packs;
    struct { const char *text; uint16_t next; uint8_t pack; } more[BRAIN_MAX_LINES]; int mores;   /* the packs' lines, those of one set linked; next: which one + 1, 0 = the last */
    uint16_t first[BRAIN_MAX_SETS], last_of[BRAIN_MAX_SETS];             /* the first and the last of a set in more: which one + 1 */
    uint32_t packs_of[BRAIN_MAX_SETS];                                   /* which packs have lines for a set */
    int open, worried;          /* listening without the wake word; the last question was 'are you okay?' */
    uint32_t named;             /* the packs she named when she offered it, a bit each */
    int ask, unsure;            /* the intent just offered, how often it was unsure in a row */
    const char *w[BRAIN_MAX_WORDS]; int nw;
    char text[640], out[BRAIN_REPLY], last[BRAIN_REPLY];
    float x[BRAIN_MAX_TOKENS][BRAIN_MAX_DIM], q[BRAIN_MAX_TOKENS][BRAIN_MAX_DIM], k[BRAIN_MAX_TOKENS][BRAIN_MAX_DIM], v[BRAIN_MAX_TOKENS][BRAIN_MAX_DIM];
    float wide[BRAIN_MAX_DIM * 4], prob[BRAIN_MAX_INTENTS];
} brain_t;

/* NULL when the pack is good, otherwise what is wrong with it. The pack must be 4-byte aligned and stay in place. */
const char *brain_open(brain_t *b, const void *pack, size_t size, const brain_host_t *host);
/* More jokes, stories and facts, about one thing (main/topic.h). NULL when they are in, otherwise what is wrong. The text must
   stay in place. Only what children ask her to tell can come from a pack: never what she says to a child in trouble. */
const char *brain_add(brain_t *b, const char *pack, size_t size);
/* How to ask her for something from the pack that was added as number which: a joke about dinosaurs */
void brain_invite(const brain_t *b, int which, char *to, size_t size);
brain_result_t brain_hear(brain_t *b, const char *said);
/* The same, for speech without the wake word after she asked something. BRAIN_QUIET, and nothing changed, when it does
   not fit as an answer: it was the television, or someone else. */
brain_result_t brain_hear_answer(brain_t *b, const char *said);
/* What she will say when she is next asked for a joke, a story ...: chosen now, so that the toy can get it ready.
   Nothing is said and the talk does not change. which: 0, 1, 2 ...; 0 is returned when there are no more. */
int brain_next(brain_t *b, int which, char *to, size_t size);
void brain_forget(brain_t *b);                                          /* what was being asked: a new talk begins */
const char *brain_info(const brain_t *b, const char *key);              /* a line of pack.txt, or NULL */
#endif
