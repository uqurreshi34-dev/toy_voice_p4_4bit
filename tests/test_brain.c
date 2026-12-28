// The toy's brain on a PC: the board's own check (thinking_check in main/thinking.c), with the same sentences;
// then what she says to a go at a riddle (tests/riddles.txt).
//   gcc -O2 -Imain tests/test_brain.c main/brain.c -lm -o brain_test && ./brain_test knowledge/jenny.brain main/check.txt
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "brain.h"

#define SURE_SLACK 0.02f  // as on the board
#define RIDDLES "tests/riddles.txt"

static uint32_t any(void *user) { (void)user; return (uint32_t)rand(); }

static char *trim(char *s)
{
    s += strspn(s, " ");
    for (size_t n = strlen(s); n && s[n - 1] == ' ';) s[--n] = 0;
    return s;
}

// How many lines of the file go wrong. A go at a riddle ends it: right, or wrong with the answer.
static int riddles(brain_t *brain, FILE *file)
{
    static char line[640];
    int all = 0, bad = 0;
    while (fgets(line, sizeof line, file)) {
        line[strcspn(line, "\r\n")] = 0;
        char *heard = strchr(line, '|'), *want = heard ? strchr(heard + 1, '|') : NULL;
        if (line[0] == '#' || !want) continue;
        *heard++ = *want++ = 0;
        const char *riddle = trim(line);
        heard = trim(heard), want = trim(want);
        int asked = 0;
        for (int i = 0; i < 1000 && !asked; ++i) {
            brain_forget(brain);
            asked = strstr(brain_hear(brain, "tell me a riddle").reply, riddle) != NULL;
        }
        const brain_result_t r = brain_hear_answer(brain, heard);
        const char *got = r.by != BRAIN_BY_GAME ? r.act == BRAIN_QUIET ? "ignored" : "other" : r.asks ? "wrong" : "right";  // after a wrong go she offers another
        if (!asked || strcmp(got, want)) printf("  %s | %s: %s, expected %s: %s\n", riddle, heard, asked ? got : "was never asked", want, r.reply), ++bad;
        ++all;
    }
    printf("RIDDLES: %d of %d as expected\n", all - bad, all);
    return bad || !all;
}

int main(int count, char **args)
{
    static brain_t brain;
    static char line[640];
    FILE *f = count >= 3 ? fopen(args[1], "rb") : NULL, *check = f ? fopen(args[2], "r") : NULL, *goes = check ? fopen(count > 3 ? args[3] : RIDDLES, "r") : NULL;
    if (!goes) { fprintf(stderr, "usage: %s brain-pack check.txt [riddles.txt]\n", args[0]); return 2; }
    fseek(f, 0, SEEK_END);
    const size_t size = (size_t)ftell(f);
    rewind(f);
    void *pack = malloc(size);
    if (!pack || fread(pack, 1, size, f) != size) { fprintf(stderr, "cannot read %s\n", args[1]); return 2; }
    const brain_host_t host = {.random = any};
    const char *wrong = brain_open(&brain, pack, size, &host);
    if (wrong) { printf("the pack is bad: %s\n", wrong); return 1; }

    int all = 0, same = 0;
    while (fgets(line, sizeof line, check)) {
        line[strcspn(line, "\r\n")] = 0;
        char *intent = strchr(line, '\t'), *guess = intent ? strchr(intent + 1, '\t') : NULL, *sure = guess ? strchr(guess + 1, '\t') : NULL;
        if (!sure) continue;
        *intent++ = *guess++ = *sure++ = 0;
        brain_forget(&brain);
        const brain_result_t r = brain_hear(&brain, line);
        const int ok = !strcmp(r.intent ? r.intent : "-", intent) && !strcmp(r.guess ? r.guess : "-", guess) && fabsf(r.sure - strtof(sure, NULL)) <= SURE_SLACK;
        if (!ok) printf("  differs: %s -> %s, expected %s\n", line, r.intent ? r.intent : "-", intent);
        ++all;
        same += ok;
    }
    printf("BRAIN CHECK: %d of %d answers as expected\n", same, all);
    const int wrong_goes = riddles(&brain, goes);
    return all && same == all && !wrong_goes ? 0 : 1;
}
