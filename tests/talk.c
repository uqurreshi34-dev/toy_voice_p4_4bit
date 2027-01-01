// The toy's brain on a PC, to talk to: gcc -O2 -Imain tests/talk.c main/brain.c main/topic.c -lm -o talk && ./talk knowledge/jenny.brain [pack ...]
// A line from the keyboard is what a child says with the wake word. > in front: without it, as an answer. An empty line: a new talk.
// For each line it prints what she understood, whether she asks something, and what she says. Used by tests/test_topics.py.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "brain.h"

static uint32_t any(void *user) { (void)user; return (uint32_t)rand() * 2u; }

static void *load(const char *name, size_t *size)
{
    FILE *file = fopen(name, "rb");
    if (!file || fseek(file, 0, SEEK_END)) return NULL;
    *size = (size_t)ftell(file);
    rewind(file);
    void *data = malloc(*size ? *size : 1);
    const size_t got = fread(data, 1, *size, file);
    fclose(file);
    return got == *size ? data : NULL;
}

int main(int count, char **names)
{
    static brain_t brain;
    static char line[1000];
    const brain_host_t host = {.random = any};
    for (int i = 1; i < count; ++i) {
        size_t size = 0;
        void *data = load(names[i], &size);
        const char *wrong = !data ? "it cannot be read" : i == 1 ? brain_open(&brain, data, size, &host) : brain_add(&brain, data, size);
        if (wrong) { printf("%s: %s\n", names[i], wrong); return 1; }
    }
    if (count < 2) return 2;
    while (fgets(line, sizeof line, stdin)) {
        line[strcspn(line, "\r\n")] = 0;
        if (!line[0]) { brain_forget(&brain); continue; }
        char invite[100];
        if (!strncmp(line, "? ", 2)) { brain_invite(&brain, atoi(line + 2), invite, sizeof invite); printf("%s\n", invite); continue; }
        const brain_result_t r = line[0] == '>' ? brain_hear_answer(&brain, line + 1) : brain_hear(&brain, line);
        printf("%s\t%s\t%s\n", r.intent ? r.intent : "-", r.asks ? "asks" : r.act == BRAIN_QUIET ? "quiet" : "says", r.act == BRAIN_QUIET ? "" : r.reply);
        fflush(stdout);
    }
    return 0;
}
