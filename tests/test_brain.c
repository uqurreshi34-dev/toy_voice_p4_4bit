// The toy's brain on a PC: the board's own check (thinking_check in main/thinking.c), with the same sentences.
//   gcc -O2 -Imain tests/test_brain.c main/brain.c main/topic.c -lm -o brain_test && ./brain_test knowledge/jenny.brain main/check.txt
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "brain.h"

#define SURE_SLACK 0.02f  // as on the board

static uint32_t any(void *user) { (void)user; return (uint32_t)rand(); }

int main(int count, char **args)
{
    static brain_t brain;
    static char line[640];
    FILE *f = count >= 3 ? fopen(args[1], "rb") : NULL, *check = f ? fopen(args[2], "r") : NULL;
    if (!check) { fprintf(stderr, "usage: %s brain-pack check.txt\n", args[0]); return 2; }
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
    return all && same == all ? 0 : 1;
}
