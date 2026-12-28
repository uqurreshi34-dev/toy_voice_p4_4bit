#include "wake_cut.h"
#include <ctype.h>
#include <string.h>

#define LETTERS 32       // of a wake word
// A wake word is there when no more than this many percent of its letters differ. Measured on 484 sentences in many
// voices: 392 come out exactly right (291 when the sound started at the end of the wake word), and none of the
// sentences without a wake word loses anything; at 67, 29 of them do.
#define MOST_DIFFERENT 56
#define DIFFERENT 2      // the cost of a letter too many, too few or wrong
#define INSIDE_A_WORD 3  // the end of a word is a likelier place to cut than the middle of one

static int least(int a, int b) { return a < b ? a : b; }

void wake_cut(char *text, const char *wake_word)
{
    char wake[LETTERS];
    int n = 0, cost[LETTERS + 1];  // cost[k]: turning the text so far into the first k letters of the wake word
    for (const char *w = wake_word; *w && n < LETTERS; ++w)
        if (isalpha((unsigned char)*w)) wake[n++] = (char)tolower((unsigned char)*w);
    for (int k = 0; k <= n; ++k) cost[k] = k * DIFFERENT;

    int best = n * DIFFERENT * MOST_DIFFERENT / 100 + 1;
    const char *cut = text;
    for (const char *t = text; *t; ++t) {
        if (!isalpha((unsigned char)*t)) continue;
        const char letter = (char)tolower((unsigned char)*t);
        int before = cost[0];
        cost[0] += DIFFERENT;
        for (int k = 1; k <= n; ++k) {
            const int change = before + (wake[k - 1] == letter ? 0 : DIFFERENT);
            before = cost[k];
            cost[k] = least(change, least(cost[k], cost[k - 1]) + DIFFERENT);
        }
        const int all = cost[n] + (isalpha((unsigned char)t[1]) || t[1] == '\'' ? INSIDE_A_WORD : 0);
        if (all < best) {
            best = all;
            cut = t + 1;
        }
    }
    while (*cut == ' ') ++cut;
    memmove(text, cut, strlen(cut) + 1);
}
