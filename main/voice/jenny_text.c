// jenny_text.h. Tables in jenny_heteronyms.h (tools/make_heteronym_model.py); the Python twin that
// tools/test_heteronyms.py compares this file against is tools/heteronym_ref.py.
#include "jenny_text.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "jenny_heteronyms.h"
#include "jenny_respell.h"
#ifdef ESP_PLATFORM
#include "esp_attr.h"
#define JT_BIG EXT_RAM_BSS_ATTR
#else
#define JT_BIG
#endif

#define MAX_TOKENS 256
#define MAX_TOKEN 64
#define MAX_FEATURE 256

// ---- to_ascii ---------------------------------------------------------------------------------------

static uint32_t next_code(const unsigned char **s)
{
    uint32_t c = *(*s)++;
    int extra = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
    c &= extra == 3 ? 0x07 : extra == 2 ? 0x0F : extra == 1 ? 0x1F : 0x7F;
    while (extra-- > 0 && (**s & 0xC0) == 0x80) c = (c << 6) | (*(*s)++ & 0x3F);
    return c;
}

size_t jenny_to_ascii(const char *text, char *out, size_t out_size)
{
    const unsigned char *s = (const unsigned char *)text;
    size_t n = 0;
    while (*s && n + 1 < out_size) {
        const uint32_t c = next_code(&s);
        if (c < 0x80) {
            out[n++] = (char)c;
            continue;
        }
        if (c > 0xFFFF) continue;
        int lo = 0, hi = HET_N_ASCII - 1;
        while (lo <= hi) {
            const int mid = (lo + hi) / 2;
            if (het_ascii_code[mid] == c) {
                for (const char *a = het_ascii_text[mid]; *a && n + 1 < out_size; ++a) out[n++] = *a;
                break;
            }
            if (het_ascii_code[mid] < c) lo = mid + 1; else hi = mid - 1;
        }
    }
    out[n] = 0;
    return n;
}

// ---- tokens: jenny_text._TOKEN = [A-Za-z]+(?:'[A-Za-z]+)?|\d+|[^\sA-Za-z\d] -----------------------

static int tokenize(const char *s, char tokens[][MAX_TOKEN], int max_tokens)
{
    int n = 0;
    while (*s && n < max_tokens) {
        const char *start = s;
        if (isalpha((unsigned char)*s)) {
            while (isalpha((unsigned char)*s)) ++s;
            if (*s == '\'' && isalpha((unsigned char)s[1])) {
                ++s;
                while (isalpha((unsigned char)*s)) ++s;
            }
        } else if (isdigit((unsigned char)*s)) {
            while (isdigit((unsigned char)*s)) ++s;
        } else if (isspace((unsigned char)*s)) {
            ++s;
            continue;
        } else {
            ++s;
        }
        size_t len = (size_t)(s - start);
        if (len >= MAX_TOKEN) len = MAX_TOKEN - 1;
        memcpy(tokens[n], start, len);
        tokens[n][len] = 0;
        ++n;
    }
    return n;
}

// _WORD = ^[A-Za-z]+(?:'[A-Za-z]+)?$
static int is_word(const char *t)
{
    if (!isalpha((unsigned char)*t)) return 0;
    while (isalpha((unsigned char)*t)) ++t;
    if (*t == '\'') {
        ++t;
        if (!isalpha((unsigned char)*t)) return 0;
        while (isalpha((unsigned char)*t)) ++t;
    }
    return *t == 0;
}

// ---- the student --------------------------------------------------------------------------------------

static int find_string(const char *const *table, int n, const char *key)
{
    int lo = 0, hi = n - 1;
    while (lo <= hi) {
        const int mid = (lo + hi) / 2;
        const int c = strcmp(table[mid], key);
        if (c == 0) return mid;
        if (c < 0) lo = mid + 1; else hi = mid - 1;
    }
    return -1;
}

// lt(x): the word's usual type from the list; S at a sentence edge, x for other words, . otherwise.
static char word_type(const char *x)
{
    for (int lo = 0, hi = HET_N_LEXICON - 1; lo <= hi;) {
        const int mid = (lo + hi) / 2;
        const int c = strcmp(het_lexicon_text + het_lexicon_at[mid], x);
        if (c == 0) return het_lexicon_type[mid];
        if (c < 0) lo = mid + 1; else hi = mid - 1;
    }
    if (!strcmp(x, "<s>") || !strcmp(x, "</s>")) return 'S';
    return isalpha((unsigned char)x[0]) ? 'x' : '.';
}

static uint64_t fnv1a64(const char *s)
{
    uint64_t h = 0xcbf29ce484222325ULL;
    for (; *s; ++s) h = (h ^ (unsigned char)*s) * 0x100000001b3ULL;
    return h;
}

static void add_feature(int32_t sums[5], const char *f)
{
    const uint64_t h = fnv1a64(f);
    int lo = 0, hi = HET_N_FEATURES - 1;
    while (lo <= hi) {
        const int mid = (lo + hi) / 2;
        if (het_feature_hash[mid] == h) {
            for (int c = 0; c < 5; ++c) sums[c] += het_feature_weight[mid][c];
            return;
        }
        if (het_feature_hash[mid] < h) lo = mid + 1; else hi = mid - 1;
    }
}

// The last n characters of s (Python s[-n:]).
static const char *tail(const char *s, size_t n)
{
    const size_t len = strlen(s);
    return len > n ? s + len - n : s;
}

// Joins the parts (a NULL-terminated list) into f, as Python's string concatenation; a feature that
// would not fit is left out (none comes close: tokens are at most 63 characters).
static int join(char *f, size_t size, ...)
{
    va_list ap;
    va_start(ap, size);
    size_t n = 0;
    for (const char *p = va_arg(ap, const char *); p; p = va_arg(ap, const char *)) {
        const size_t len = strlen(p);
        if (n + len + 1 > size) { va_end(ap); return 0; }
        memcpy(f + n, p, len);
        n += len;
    }
    va_end(ap);
    f[n] = 0;
    return 1;
}

// The student's class for word k: 0 keep, 1 'the _', 2 'he _', 3 'I have _', 4 'they _'.
static int judge(char lower[][MAX_TOKEN], int n, int k)
{
    const char *w = lower[k];
    const char *p1 = k >= 1 ? lower[k - 1] : "<s>", *p2 = k >= 2 ? lower[k - 2] : "<s>";
    const char *n1 = k + 1 < n ? lower[k + 1] : "</s>", *n2 = k + 2 < n ? lower[k + 2] : "</s>";
    const char t1[2] = {word_type(p1), 0}, t2[2] = {word_type(p2), 0};
    const char u1[2] = {word_type(n1), 0}, u2[2] = {word_type(n2), 0};
    int32_t s[5] = {0};
    char f[MAX_FEATURE];

#define F(...) do { if (join(f, sizeof f, __VA_ARGS__, (const char *)NULL)) add_feature(s, f); } while (0)
    F("w=", w);
    F("p1=", p1);
    F("n1=", n1);
    F("p2=", p2);
    F("n2=", n2);
    F("w,p1=", w, "|", p1);
    F("w,n1=", w, "|", n1);
    F("w,p2p1=", w, "|", p2, "|", p1);
    F("w,p1n1=", w, "|", p1, "|", n1);
    F("p1s=", tail(p1, 2));
    F("n1s=", tail(n1, 2));
    F("w,p1s=", w, "|", tail(p1, 2));
    F("w,n1s=", w, "|", tail(n1, 3));
    F("p1t=", t1);
    F("n1t=", u1);
    F("p2t=", t2);
    F("n2t=", u2);
    F("w,p1t=", w, "|", t1);
    F("w,n1t=", w, "|", u1);
    F("w,p1t,n1t=", w, "|", t1, "|", u1);
    F("p2t,p1t=", t2, t1);
    F("p1t,n1t=", t1, u1);
    F("w,p2t,p1t=", w, "|", t2, t1);
#undef F

    int best = 0;
    float best_score = het_bias[0] + HET_SCALE * (float)s[0];
    for (int c = 1; c < 5; ++c) {
        const float score = het_bias[c] + HET_SCALE * (float)s[c];
        if (score > best_score) { best = c; best_score = score; }
    }
    return best;
}

// ---- resolve: jenny_text.heteronyms' inner function ----------------------------------------------------

// Length of s without trailing characters from set (UTF-8 aware, as str.rstrip(set)).
static size_t rstrip_len(const char *s, size_t len, const char *set)
{
    while (len > 0) {
        size_t start = len - 1;
        while (start > 0 && ((unsigned char)s[start] & 0xC0) == 0x80) --start;
        const size_t clen = len - start;
        int found = 0;
        for (const char *p = set; *p;) {
            size_t plen = 1;
            while (((unsigned char)p[plen] & 0xC0) == 0x80) ++plen;
            if (plen == clen && !memcmp(p, s + start, clen) && !(clen == 1 && *p == ' ')) { found = 1; break; }
            p += plen;
        }
        if (!found) break;
        len = start;
    }
    return len;
}

int jenny_heteronyms(const char *text, const char *phonemes, const char *punctuation, char *out, size_t out_size)
{
    static char ascii[2048];
    // 32 KB of work space: in PSRAM on the chip, leaving fast internal RAM for the voice maths.
    static JT_BIG char tokens[MAX_TOKENS][MAX_TOKEN], lower[MAX_TOKENS][MAX_TOKEN];
    jenny_to_ascii(text, ascii, sizeof ascii);
    const int n = tokenize(ascii, tokens, MAX_TOKENS);
    for (int i = 0; i < n; ++i) {
        size_t j = 0;
        for (; tokens[i][j]; ++j) lower[i][j] = (char)tolower((unsigned char)tokens[i][j]);
        lower[i][j] = 0;
    }

    // Phoneme words, split on single spaces (as str.split(" ")).
    const size_t plen = strlen(phonemes);
    char *buf = malloc(plen + 1);
    char **words = malloc(sizeof(char *) * (plen + 1));
    char **replaced = calloc(plen + 1, sizeof(char *));
    if (!buf || !words || !replaced) { free(buf); free(words); free(replaced); return -1; }
    memcpy(buf, phonemes, plen + 1);
    int nw = 0;
    words[nw++] = buf;
    for (char *p = buf; *p; ++p)
        if (*p == ' ') { *p = 0; words[nw++] = p + 1; }

    int cursor = 0, changed = 0;
    for (int k = 0; k < n; ++k) {
        if (!is_word(tokens[k])) continue;
        const int w = find_string(het_words, HET_N_WORDS, lower[k]);
        if (w < 0) continue;
        const int cls = judge(lower, n, k);
        if (cls == 0) continue;
        const char *want = het_readings[w][cls - 1];
        for (int i = cursor; i < nw; ++i) {
            const char *word = replaced[i] ? replaced[i] : words[i];
            const size_t core = rstrip_len(word, strlen(word), punctuation);
            int known = 0;
            for (int c = 0; c < 4 && !known; ++c)
                known = strlen(het_readings[w][c]) == core && !memcmp(het_readings[w][c], word, core);
            if (known) {
                const size_t rest = strlen(word) - core;
                char *nw_ = malloc(strlen(want) + rest + 1);
                if (!nw_) break;
                memcpy(nw_, want, strlen(want));
                memcpy(nw_ + strlen(want), word + core, rest + 1);
                free(replaced[i]);
                replaced[i] = nw_;
                cursor = i + 1;
                ++changed;
                break;
            }
        }
    }

    // " ".join(out), then whitespace runs to one space (_WHITESPACE.sub(" ", ...)).
    size_t o = 0;
    int ok = 1, last_space = 0;
    for (int i = 0; i < nw && ok; ++i) {
        const char *word = replaced[i] ? replaced[i] : words[i];
        const char *parts[2] = {i ? " " : "", word};
        for (int q = 0; q < 2 && ok; ++q)
            for (const char *p = parts[q]; *p; ++p) {
                const int space = isspace((unsigned char)*p);
                if (space && last_space) continue;
                if (o + 1 >= out_size) { ok = 0; break; }
                out[o++] = space ? ' ' : *p;
                last_space = space;
            }
    }
    out[o] = 0;
    for (int i = 0; i < nw; ++i) free(replaced[i]);
    free(buf);
    free(words);
    free(replaced);
    return ok ? changed : -1;
}

// ---- jenny_text.respell ----------------------------------------------------------------------------

int jenny_respell(const char *phonemes, const char *punctuation, char *out, size_t out_size)
{
    size_t n = 0;
    int changed = 0;
    for (const char *word = phonemes;;) {
        const char *end = strchr(word, ' ');
        const size_t len = end ? (size_t)(end - word) : strlen(word);
        const size_t core = rstrip_len(word, len, punctuation);
        const char *use = word;
        size_t use_len = core;
        int lo = 0, hi = JENNY_RESPELL_N - 1;
        while (core && lo <= hi) {
            const int mid = (lo + hi) / 2;
            const char *key = jenny_respell_from[mid];
            const size_t klen = strlen(key);
            int cmp = memcmp(word, key, core < klen ? core : klen);
            if (!cmp) cmp = (core > klen) - (core < klen);
            if (!cmp) { use = jenny_respell_to[mid]; use_len = strlen(use); ++changed; break; }
            if (cmp < 0) hi = mid - 1; else lo = mid + 1;
        }
        if (n + use_len + (len - core) + 2 > out_size) return -1;
        memcpy(out + n, use, use_len);
        n += use_len;
        memcpy(out + n, word + core, len - core);
        n += len - core;
        if (!end) break;
        out[n++] = ' ';
        word = end + 1;
    }
    out[n] = 0;
    return changed;
}
