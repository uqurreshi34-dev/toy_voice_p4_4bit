// jenny_phonemize.h. Each function names the Python it copies (JARVIS jenny_text, phonemizer 3.4.0:
// backend/base.py, backend/espeak/espeak.py and wrapper.py, punctuation.py, language_switch.py).
// tools/test_phonemize.py checks the output against JARVIS's own on many sentences.
#include "jenny_phonemize.h"

#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "espeak-ng/speak_lib.h"
#include "jenny_text.h"

// ---- a growing string ----------------------------------------------------------------------------------

typedef struct {
    char *s;
    size_t len, cap;
    int failed;
} str_t;

static void s_add(str_t *b, const char *p, size_t n)
{
    if (b->failed) return;
    if (b->len + n + 1 > b->cap) {
        size_t cap = b->cap ? b->cap * 2 : 64;
        while (cap < b->len + n + 1) cap *= 2;
        char *s = realloc(b->s, cap);
        if (!s) { b->failed = 1; return; }
        b->s = s;
        b->cap = cap;
    }
    memcpy(b->s + b->len, p, n);
    b->len += n;
    b->s[b->len] = 0;
}

static void s_cat(str_t *b, const char *p) { s_add(b, p, strlen(p)); }
static char *s_take(str_t *b) { if (!b->s) s_add(b, "", 0); return b->failed ? NULL : b->s; }

static int put(const char *s, char *out, size_t out_size)
{
    const size_t n = strlen(s);
    if (n + 1 > out_size) return -1;
    memcpy(out, s, n + 1);
    return (int)n;
}

// Python's \s and str.isspace() for ASCII: space, \t \n \v \f \r and \x1c-\x1f.
static int py_space(char c) { return c == ' ' || (c >= '\t' && c <= '\r') || (c >= 0x1c && c <= 0x1f); }

// ---- jenny_text.spell_money -----------------------------------------------------------------------------

// _MONEY_WORDS: a currency sign (UTF-8) and its words: one, many, one hundredth, many hundredths.
static const struct {
    const char *sign;
    const char *words[4];
} MONEY_WORDS[] = {
    {"$", {"dollar", "dollars", "cent", "cents"}},
    {"\xc2\xa3", {"pound", "pounds", "penny", "pence"}},
    {"\xe2\x82\xac", {"euro", "euros", "cent", "cents"}},
};
static const char *const MONEY_SCALES[] = {"thousand", "million", "billion", "trillion"};

static int ascii_digit(char c) { return c >= '0' && c <= '9'; }
static int ascii_alnum(char c) { return ascii_digit(c) || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
static int ascii_space(char c) { return c == ' ' || (c >= '\t' && c <= '\r'); }  // \s under re.ASCII

// Matches _MONEY at t: sign, (\d+(?:,\d{3})*), (?:\.(\d+))?, (?:\s+(thousand|...)\b)?. Returns the
// length matched (0: no match) and the parts' offsets and lengths.
typedef struct { int sign; size_t whole, whole_len, frac, frac_len, scale, scale_len; } money_t;

static size_t match_money(const char *t, money_t *m)
{
    m->sign = -1;
    size_t i = 0;
    for (int k = 0; k < (int)(sizeof MONEY_WORDS / sizeof MONEY_WORDS[0]); ++k) {
        const size_t n = strlen(MONEY_WORDS[k].sign);
        if (!strncmp(t, MONEY_WORDS[k].sign, n)) { m->sign = k; i = n; break; }
    }
    if (m->sign < 0 || !ascii_digit(t[i])) return 0;
    m->whole = i;
    while (ascii_digit(t[i])) ++i;
    while (t[i] == ',' && ascii_digit(t[i + 1]) && ascii_digit(t[i + 2]) && ascii_digit(t[i + 3])) i += 4;
    m->whole_len = i - m->whole;
    m->frac_len = m->scale_len = 0;
    m->frac = m->scale = 0;
    if (t[i] == '.' && ascii_digit(t[i + 1])) {
        m->frac = ++i;
        while (ascii_digit(t[i])) ++i;
        m->frac_len = i - m->frac;
    }
    size_t j = i;
    while (ascii_space(t[j])) ++j;
    if (j > i) {
        for (int k = 0; k < 4; ++k) {
            const size_t n = strlen(MONEY_SCALES[k]);
            if (!strncasecmp(t + j, MONEY_SCALES[k], n) && !ascii_alnum(t[j + n]) && t[j + n] != '_') {
                m->scale = j;
                m->scale_len = n;
                i = j + n;
                break;
            }
        }
    }
    return i;
}

// jenny_text._spell_money for one match, appended to b.
static void say_money(str_t *b, const char *t, const money_t *m, char before)
{
    const char *const *w = MONEY_WORDS[m->sign].words;
    const char *whole = t + m->whole, *frac = t + m->frac;
    if (ascii_alnum(before)) s_cat(b, " ");

    if (m->scale_len) {
        s_add(b, whole, m->whole_len);
        if (m->frac_len) { s_cat(b, "."); s_add(b, frac, m->frac_len); }
        s_cat(b, " ");
        s_add(b, t + m->scale, m->scale_len);
        s_cat(b, " ");
        s_cat(b, w[1]);
        return;
    }
    if (m->frac_len > 2) {
        s_add(b, whole, m->whole_len);
        s_cat(b, ".");
        s_add(b, frac, m->frac_len);
        s_cat(b, " ");
        s_cat(b, w[1]);
        return;
    }
    int nonzero = 0;
    for (size_t k = 0; k < m->whole_len; ++k)
        if (ascii_digit(whole[k]) && whole[k] != '0') nonzero = 1;
    const int small = m->frac_len ? (frac[0] - '0') * 10 + (m->frac_len > 1 ? frac[1] - '0' : 0) : 0;
    int said = 0;
    if (!m->frac_len || nonzero) {
        s_add(b, whole, m->whole_len);
        s_cat(b, " ");
        s_cat(b, m->whole_len == 1 && whole[0] == '1' ? w[0] : w[1]);
        said = 1;
    }
    if (small) {
        char num[4];
        int n = 0;
        if (small >= 10) num[n++] = (char)('0' + small / 10);
        num[n++] = (char)('0' + small % 10);
        if (said) s_cat(b, " and ");
        s_add(b, num, (size_t)n);
        s_cat(b, " ");
        s_cat(b, small == 1 ? w[2] : w[3]);
        said = 1;
    }
    if (!said) { s_cat(b, "0 "); s_cat(b, w[1]); }
}

char *jenny_spell_money(const char *text)
{
    str_t b = {0};
    for (size_t i = 0; text[i];) {
        money_t m;
        const size_t n = match_money(text + i, &m);
        if (n) {
            say_money(&b, text + i, &m, i ? text[i - 1] : 0);
            i += n;
        } else {
            s_add(&b, text + i, 1);
            ++i;
        }
    }
    return s_take(&b);
}

// ---- jenny_text.spell_web -------------------------------------------------------------------------------

static int web_name_char(char c) { return ascii_alnum(c) || c == '-'; }                  // _WEB_NAME
static int web_run_char(char c) { return web_name_char(c) || (c && strchr("_.@/", c)); } // _WEB_RUN

// jenny_text._web_address on run[0..n) (no trailing ./-_@).
static int web_address(const char *run, size_t n)
{
    size_t at = n;  // the last '@' (rpartition)
    for (size_t k = n; k-- > 0;)
        if (run[k] == '@') { at = k; break; }
    size_t host = 0;
    if (at < n) {
        if (at == 0) return 0;
        for (size_t k = 0; k < at; ++k)
            if (run[k] == '@' || run[k] == '/') return 0;
        host = at + 1;
    }
    size_t host_end = host;
    while (host_end < n && run[host_end] != '/') ++host_end;
    // host: 2+ dot-separated names, none empty, all _WEB_NAME; the last letters only, 2+ long.
    int names = 0;
    size_t name = host;
    for (size_t k = host; k <= host_end; ++k) {
        if (k < host_end && run[k] != '.') {
            if (!web_name_char(run[k])) return 0;
            continue;
        }
        if (k == name) return 0;  // an empty name
        ++names;
        if (k == host_end) {
            if (k - name < 2) return 0;
            for (size_t q = name; q < k; ++q)
                if (!((run[q] >= 'a' && run[q] <= 'z') || (run[q] >= 'A' && run[q] <= 'Z'))) return 0;
        }
        name = k + 1;
    }
    if (names < 2) return 0;
    // path: no empty part between slashes (and none at the end).
    if (host_end < n)
        for (size_t k = host_end; k < n; ++k)
            if (run[k] == '/' && (k + 1 == n || run[k + 1] == '/')) return 0;
    return 1;
}

char *jenny_spell_web(const char *text)
{
    static const char *const SCHEMES[] = {"https://", "http://"};
    str_t b = {0};
    const size_t len = strlen(text);
    for (size_t i = 0; i < len;) {
        if (i && web_run_char(text[i - 1])) {  // inside a run already passed over
            s_add(&b, text + i, 1);
            ++i;
            continue;
        }
        size_t j = i;
        for (int k = 0; k < 2; ++k) {
            const size_t n = strlen(SCHEMES[k]);
            if (!strncasecmp(text + i, SCHEMES[k], n)) { j = i + n; break; }
        }
        size_t end = j;
        while (end < len && web_run_char(text[end])) ++end;
        size_t stop = end;
        while (stop > j && strchr("./-_@", text[stop - 1])) --stop;
        if (stop > j && web_address(text + j, stop - j)) {
            for (size_t k = j; k < stop; ++k) {
                const char c = text[k];
                if (c == '.') s_cat(&b, " dot ");
                else if (c == '@') s_cat(&b, " at ");
                else if (c == '/') s_cat(&b, " slash ");
                else if (c == '-') s_cat(&b, " dash ");
                else if (c == '_') s_cat(&b, " underscore ");
                else s_add(&b, &c, 1);
            }
            for (size_t k = stop; k < end; ++k)  // a closing slash is not said
                if (text[k] != '/') s_add(&b, text + k, 1);
            i = end;
        } else {
            s_add(&b, text + i, 1);
            ++i;
        }
    }
    return s_take(&b);
}

// ---- jenny_text.pre_phonemize ---------------------------------------------------------------------------

// MB_iSTFT_VITS text/cleaners.py's abbreviations (MIT, Keith Ito), in their order.
static const char *const ABBREVIATIONS[][2] = {
    {"mrs", "missus"}, {"mr", "mister"}, {"dr", "doctor"}, {"st", "saint"}, {"co", "company"},
    {"jr", "junior"}, {"maj", "major"}, {"gen", "general"}, {"drs", "doctors"}, {"rev", "reverend"},
    {"lt", "lieutenant"}, {"hon", "honorable"}, {"sgt", "sergeant"}, {"capt", "captain"},
    {"esq", "esquire"}, {"ltd", "limited"}, {"col", "colonel"}, {"ft", "fort"},
};

static int word_char(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'; }

int jenny_pre_phonemize(const char *text, char *out, size_t out_size)
{
    char *money = jenny_spell_money(text);  // money and web addresses first, while their signs are there
    if (!money) return -1;
    char *spelled = jenny_spell_web(money);
    free(money);
    if (!spelled) return -1;
    const size_t cap = strlen(spelled) * 8 + 16;  // to_ascii can grow text (e.g. a degree sign)
    char *a = malloc(cap);
    if (!a) { free(spelled); return -1; }
    jenny_to_ascii(spelled, a, cap);
    free(spelled);
    for (char *p = a; *p; ++p)
        if (*p >= 'A' && *p <= 'Z') *p = (char)(*p - 'A' + 'a');

    // re.sub(r"\bshort\.", long, text, flags=IGNORECASE), each in turn (the text is lower case now).
    for (size_t k = 0; k < sizeof ABBREVIATIONS / sizeof ABBREVIATIONS[0]; ++k) {
        const char *shrt = ABBREVIATIONS[k][0], *lng = ABBREVIATIONS[k][1];
        const size_t sl = strlen(shrt);
        str_t b = {0};
        for (size_t i = 0; a[i];) {
            if (!strncmp(a + i, shrt, sl) && a[i + sl] == '.' && (i == 0 || !word_char(a[i - 1]))) {
                s_cat(&b, lng);
                i += sl + 1;
            } else {
                s_add(&b, a + i, 1);
                ++i;
            }
        }
        char *next = s_take(&b);
        if (!next) { free(a); return -1; }
        free(a);
        a = next;
    }

    // _BRACKETS out; _SPACE_BEFORE_PUNCTUATION (\s+ before ;:,.!?) out; _WHITESPACE runs -> " "; strip.
    str_t b = {0};
    for (size_t i = 0; a[i]; ++i) {
        const char c = a[i];
        if (strchr("[](){}<>", c)) continue;
        s_add(&b, &c, 1);
    }
    free(a);
    a = s_take(&b);
    if (!a) return -1;
    str_t c2 = {0};
    for (size_t i = 0; a[i];) {
        if (py_space(a[i])) {
            size_t j = i;
            while (py_space(a[j])) ++j;
            if (a[j] && strchr(";:,.!?", a[j])) { i = j; continue; }  // drop the run before the mark
            s_add(&c2, " ", 1);
            i = j;
            continue;
        }
        s_add(&c2, a + i, 1);
        ++i;
    }
    free(a);
    a = s_take(&c2);
    if (!a) return -1;
    char *start = a;
    while (*start == ' ') ++start;
    size_t n = strlen(start);
    while (n > 0 && start[n - 1] == ' ') --n;
    start[n] = 0;
    const int r = put(start, out, out_size);
    free(a);
    return r;
}

// ---- espeak-ng --------------------------------------------------------------------------------------------

int jenny_espeak_init(const char *data_path)
{
    // EspeakAPI: espeak_Initialize(AUDIO_OUTPUT_SYNCHRONOUS, 0, data_path, 0); the voice phonemizer
    // picks for "en-us" is the first non-mbrola voice of that language: gmw/en-US.
    if (espeak_Initialize(AUDIO_OUTPUT_SYNCHRONOUS, 0, data_path, 0) <= 0) return -1;
    return espeak_SetVoiceByName("gmw/en-US") == EE_OK ? 0 : -2;
}

// EspeakWrapper.text_to_phonemes: IPA with '_' between phonemes, chunk after chunk, joined by " ".
static char *text_to_phonemes(const char *text)
{
    str_t b = {0};
    const void *ptr = text;
    int first = 1;
    while (ptr) {
        const char *ph = espeak_TextToPhonemes(&ptr, espeakCHARS_UTF8, ('_' << 8) | 0x02);
        if (ph) {
            if (!first) s_cat(&b, " ");
            s_cat(&b, ph);
            first = 0;
        }
    }
    return s_take(&b);
}

// EspeakBackend._postprocess_line(line, strip=True, separator(word=" ", phone=""), with stress).
static char *postprocess_line(const char *line)
{
    // line.strip().replace('\n', ' ').replace('  ', ' ')
    const char *s = line;
    while (*s && py_space(*s)) ++s;
    size_t n = strlen(s);
    while (n > 0 && py_space(s[n - 1])) --n;
    str_t a = {0};
    for (size_t i = 0; i < n; ++i) s_add(&a, s[i] == '\n' ? " " : s + i, 1);
    char *t = s_take(&a);
    if (!t) return NULL;
    str_t b = {0};
    for (size_t i = 0; t[i];) {
        if (t[i] == ' ' && t[i + 1] == ' ') { s_add(&b, " ", 1); i += 2; }
        else { s_add(&b, t + i, 1); ++i; }
    }
    free(t);
    t = s_take(&b);
    if (!t) return NULL;
    // re.sub(r'_+', '_'), then re.sub(r'_ ', ' ')
    str_t c = {0};
    for (size_t i = 0; t[i]; ++i)
        if (!(t[i] == '_' && i > 0 && t[i - 1] == '_')) s_add(&c, t + i, 1);
    free(t);
    t = s_take(&c);
    if (!t) return NULL;
    str_t d = {0};
    for (size_t i = 0; t[i];) {
        if (t[i] == '_' && t[i + 1] == ' ') { s_add(&d, " ", 1); i += 2; }
        else { s_add(&d, t + i, 1); ++i; }
    }
    free(t);
    t = s_take(&d);
    if (!t) return NULL;
    // RemoveFlagsLanguageSwitch: re.sub(r'\(.+?\)', '', line)
    str_t e = {0};
    for (size_t i = 0; t[i];) {
        if (t[i] == '(' && t[i + 1] && t[i + 1] != '\n') {
            const char *close = strchr(t + i + 2, ')');
            const char *nl = strchr(t + i + 1, '\n');
            if (close && (!nl || nl > close)) { i = (size_t)(close - t) + 1; continue; }
        }
        s_add(&e, t + i, 1);
        ++i;
    }
    free(t);
    t = s_take(&e);
    if (!t) return NULL;
    if (!*t) return t;
    // for word in line.split(' '): word.strip(), '_' -> '', + ' '; then drop the last ' '
    str_t f = {0};
    char *p = t;
    for (;;) {
        char *sp = strchr(p, ' ');
        const size_t wl = sp ? (size_t)(sp - p) : strlen(p);
        size_t a0 = 0, a1 = wl;
        while (a0 < a1 && py_space(p[a0])) ++a0;
        while (a1 > a0 && py_space(p[a1 - 1])) --a1;
        for (size_t i = a0; i < a1; ++i)
            if (p[i] != '_') s_add(&f, p + i, 1);
        s_add(&f, " ", 1);
        if (!sp) break;
        p = sp + 1;
    }
    free(t);
    char *r = s_take(&f);
    if (r && f.len) r[f.len - 1] = 0;
    return r;
}

// ---- Punctuation.preserve / restore (default marks; the text is ASCII by now) -----------------------------

typedef struct { char *mark; char position; } mark_t;

// One mark of _marks_re: ;:!?"(){}[] (the ASCII ones of ';:,.!?¡¿—…"«»“”(){}[]'), or , and . unless
// they sit between two digits.
static int is_mark(const char *s, size_t i)
{
    const char c = s[i];
    if (c && strchr(";:!?\"(){}[]", c)) return 1;
    if (c == ',' || c == '.') {
        const int before = i > 0 && s[i - 1] >= '0' && s[i - 1] <= '9';
        const int after = s[i + 1] >= '0' && s[i + 1] <= '9';
        return !(before && after);
    }
    return 0;
}

// re.finditer(r'(\s*(?:mark)+\s*)+', line): [start, end) of each match, in order.
static int find_marks(const char *s, size_t *st, size_t *en, int max)
{
    int n = 0;
    size_t i = 0;
    const size_t len = strlen(s);
    while (i < len && n < max) {
        size_t j = i;
        while (j < len && py_space(s[j])) ++j;
        if (j < len && is_mark(s, j)) {
            size_t k = j;
            for (;;) {
                while (k < len && is_mark(s, k)) ++k;
                while (k < len && py_space(s[k])) ++k;
                if (k < len && is_mark(s, k)) continue;
                break;
            }
            st[n] = i;
            en[n] = k;
            ++n;
            i = k;
        } else {
            ++i;
        }
    }
    return n;
}

#define MAX_MARKS 128

int jenny_espeak(const char *clean, char *out, size_t out_size)
{
    size_t st[MAX_MARKS], en[MAX_MARKS];
    const int nm = find_marks(clean, st, en, MAX_MARKS);
    char *chunks[MAX_MARKS + 1];
    int nc = 0;
    mark_t marks[MAX_MARKS];
    int nmarks = 0;
    int rc = -1;
    char *outputs[MAX_MARKS + 1] = {0};

    // _preserve_line
    if (nm == 0) {
        chunks[nc++] = strdup(clean);
    } else if (nm == 1 && st[0] == 0 && en[0] == strlen(clean)) {
        marks[nmarks++] = (mark_t){strdup(clean), 'A'};
    } else {
        const size_t len = strlen(clean);
        for (int m = 0; m < nm; ++m) {
            const size_t ml = en[m] - st[m];
            char pos = 'I';
            if (m == 0 && !strncmp(clean, clean + st[m], ml)) pos = 'B';
            else if (m == nm - 1 && len >= ml && !strncmp(clean + len - ml, clean + st[m], ml)) pos = 'E';
            marks[nmarks] = (mark_t){strndup(clean + st[m], ml), pos};
            ++nmarks;
        }
        // for mark in marks: prefix, suffix = line.split(mark) [first piece, the rest re-joined]
        char *line = strdup(clean);
        for (int m = 0; m < nmarks && line; ++m) {
            char *at = strstr(line, marks[m].mark);
            if (!at) {  // split() found nothing: prefix is the whole line, suffix empty
                chunks[nc++] = line;
                line = strdup("");
                continue;
            }
            chunks[nc++] = strndup(line, (size_t)(at - line));
            char *rest = strdup(at + strlen(marks[m].mark));
            free(line);
            line = rest;
        }
        if (line) chunks[nc++] = line;
    }
    // preserve() keeps the non-empty chunks only
    int kept = 0;
    for (int i = 0; i < nc; ++i) {
        if (chunks[i] && *chunks[i]) chunks[kept++] = chunks[i];
        else free(chunks[i]);
    }
    nc = kept;

    // _phonemize_aux: each chunk through espeak and _postprocess_line
    for (int i = 0; i < nc; ++i) {
        char *raw = text_to_phonemes(chunks[i]);
        outputs[i] = raw ? postprocess_line(raw) : NULL;
        free(raw);
        if (!outputs[i]) goto done;
    }

    // Punctuation.restore(text, marks, sep(word=" "), strip=True); every mark is from line 0
    {
        str_t first = {0};  // phonemize(...)[0]: only the first restored line is used
        int have_first = 0, pos = 0, ti = 0, mi = 0;
        char **text = outputs;
        int nt = nc;
        while (ti < nt || mi < nmarks) {
            char *line = NULL;
            int line_owned = 0;
            if (mi >= nmarks) {
                line = text[ti++];
            } else if (ti >= nt) {
                str_t j = {0};
                for (; mi < nmarks; ++mi) s_cat(&j, marks[mi].mark);
                line = s_take(&j);
                line_owned = 1;
            } else if (pos == 0) {
                mark_t *mk = &marks[mi++];
                size_t tl = strlen(text[ti]);
                if (tl && text[ti][tl - 1] == ' ') text[ti][tl - 1] = 0;
                if (mk->position == 'B') {
                    str_t j = {0};
                    s_cat(&j, mk->mark);
                    s_cat(&j, text[ti]);
                    free(text[ti]);
                    text[ti] = s_take(&j);
                } else if (mk->position == 'E') {
                    str_t j = {0};
                    s_cat(&j, text[ti]);
                    s_cat(&j, mk->mark);
                    line = s_take(&j);
                    line_owned = 1;
                    ++ti;
                    pos = 1;
                } else if (mk->position == 'A') {
                    line = strdup(mk->mark);
                    line_owned = 1;
                    pos = 1;
                } else if (nt - ti == 1) {
                    str_t j = {0};
                    s_cat(&j, text[ti]);
                    s_cat(&j, mk->mark);
                    free(text[ti]);
                    text[ti] = s_take(&j);
                } else {
                    str_t j = {0};
                    s_cat(&j, text[ti]);
                    s_cat(&j, mk->mark);
                    s_cat(&j, text[ti + 1]);
                    free(text[ti + 1]);
                    text[ti + 1] = s_take(&j);
                    ++ti;
                }
            } else {
                line = text[ti++];
                pos = pos + 1;
            }
            if (line && !have_first) {
                s_cat(&first, line);
                have_first = 1;
            }
            if (line_owned) free(line);
        }
        char *result = s_take(&first);
        if (!result) goto done;
        // jenny_text.espeak: _WHITESPACE.sub(" ", ...).strip()
        str_t w = {0};
        for (size_t i = 0; result[i];) {
            if (py_space(result[i])) {
                while (py_space(result[i])) ++i;
                s_add(&w, " ", 1);
            } else {
                s_add(&w, result + i, 1);
                ++i;
            }
        }
        free(result);
        char *final = s_take(&w);
        if (!final) goto done;
        char *s = final;
        while (*s == ' ') ++s;
        size_t n = strlen(s);
        while (n > 0 && s[n - 1] == ' ') --n;
        s[n] = 0;
        rc = put(s, out, out_size);
        free(final);
    }

done:
    for (int i = 0; i < nc; ++i) {
        free(chunks[i]);
        free(outputs[i]);
    }
    for (int m = 0; m < nmarks; ++m) free(marks[m].mark);
    return rc;
}
