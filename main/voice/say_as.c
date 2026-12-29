#include "say_as.h"
#include <ctype.h>
#include <stdbool.h>
#include <string.h>

typedef struct { const char *at; size_t len; } Part;
typedef struct { char *out; size_t size, len; } Text;

static bool in_word(char c) { return isalnum((unsigned char)c) || c == '\''; }

static void add(Text *t, Part p)
{
    for (size_t i = 0; i < p.len; ++i, ++t->len)
        if (t->len + 1 < t->size) t->out[t->len] = p.at[i];
}

static Part trimmed(const char *from, const char *to)
{
    while (from < to && isspace((unsigned char)*from)) ++from;
    while (to > from && isspace((unsigned char)to[-1])) --to;
    return (Part){from, (size_t)(to - from)};
}

static bool same(Part a, Part b)
{
    if (a.len != b.len) return false;
    for (size_t i = 0; i < a.len; ++i)
        if (tolower((unsigned char)a.at[i]) != tolower((unsigned char)b.at[i])) return false;
    return true;
}

static bool look_up(const char *list, Part word, Part *said)
{
    for (const char *line = list; *line;) {
        const char *end = line + strcspn(line, "\n"), *equals = memchr(line, '=', (size_t)(end - line));
        if (*line != '#' && equals && same(trimmed(line, equals), word)) {
            *said = trimmed(equals + 1, end);
            return true;
        }
        line = *end ? end + 1 : end;
    }
    return false;
}

size_t say_as(const char *list, const char *text, char *out, size_t size)
{
    Text t = {out, size, 0};
    for (const char *p = text; *p;) {
        if (!in_word(*p)) {
            add(&t, (Part){p++, 1});
            continue;
        }
        const char *end = p;  // the whole word, hyphens and all
        while (in_word(*end) || (*end == '-' && in_word(end[1]))) ++end;
        Part word = {p, (size_t)(end - p)}, said;
        if (look_up(list, word, &said)) {
            add(&t, said);
        } else {  // or each part of it
            while (p < end) {
                Part part = {p, 0};
                while (p < end && *p != '-') ++p, ++part.len;
                add(&t, look_up(list, part, &said) ? said : part);
                if (p < end) add(&t, (Part){p++, 1});
            }
        }
        p = end;
    }
    if (size) out[t.len < size ? t.len : size - 1] = 0;
    return t.len;
}
