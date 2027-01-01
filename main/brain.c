#include "brain.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "topic.h"

/* ---- the pack ---------------------------------------------------------------------------------------------- */
enum { S_STR, S_INFO, S_SAME, S_RWORD, S_RPROG, S_RULE, S_ROUTE, S_SET, S_LINE, S_QUEST, S_QID, S_QWORD, S_ANIMAL, S_OWN, S_OWNER, S_VOCAB, S_MODEL, S_WEIGHT, S_COUNT };
enum { P_ANY, P_WORD, P_SPLIT, P_JUMP, P_END };
enum { DO_SAY, DO_STOP, DO_FACTS, DO_MATHS, DO_SPELLING, DO_TIME, DO_DATE, DO_DICE, DO_COIN, DO_ANIMAL, DO_UNUSED, DO_REPEAT, DO_LOUDER, DO_QUIETER, DO_YES, DO_NO, DO_COUNT };
enum { L_ASK, L_ARE_YOU_OK, L_UNSURE, L_UNSURE_AGAIN, L_FACT_UNKNOWN, L_NO, L_YES, L_NOTHING, L_LOUDER, L_LOUDEST, L_QUIETER, L_QUIETEST, L_NO_CLOCK, L_TIME, L_DATE, L_DICE, L_COIN,
       L_MATHS, L_MATHS_UNKNOWN, L_ZERO, L_SPELLING, L_SPELLING_UNKNOWN, L_ANIMAL, L_ANIMAL_UNKNOWN, L_ABOUT_UNKNOWN, L_ONLY, L_KNOWS, L_COUNT };   /* same order as in tools/make_defaults.py */
typedef struct { uint32_t off, len, intent; } rule_t;
typedef struct { uint32_t what, name, label; float sure; } route_t;
typedef struct { uint32_t first, count; } set_t;
typedef struct { uint32_t text, answer; } pair_t;
typedef struct { uint32_t word, asks; float weight; } qword_t;           /* the first is any word no fact has */
typedef struct { uint32_t first, count, answer; } quest_t;
typedef struct { uint32_t lo, hi; } owner_t;                          /* which intents' examples use a word: a bit each */
typedef struct { uint32_t dim, layers, heads, maxlen, vocab, intents, unk, cls; float sure, maybe, fact, sure_fact, worry, sure_alone; uint32_t answer_words; } model_t;

#define AT(type, s) ((const type *)b->sec[s].at)
#define N(type, s) ((int)(b->sec[s].len / sizeof(type)))
static const char *str(const brain_t *b, uint32_t off) { return (const char *)b->sec[S_STR].at + (off < b->sec[S_STR].len ? off : 0); }
static uint32_t crc32(const uint8_t *p, size_t n) {
    uint32_t c = ~0u, t[16];
    for (uint32_t i = 0; i < 16; i++) { uint32_t v = i; for (int k = 0; k < 4; k++) v = v >> 1 ^ (v & 1 ? 0xEDB88320u : 0); t[i] = v; }
    while (n--) { c ^= *p++; c = c >> 4 ^ t[c & 15]; c = c >> 4 ^ t[c & 15]; }
    return ~c;
}
static size_t up4(size_t n) { return (n + 3) & ~(size_t)3; }
static size_t matrix(size_t out, size_t in) { return up4(out * 4) + up4(out * in); }                 /* a scale for each row, then int8 */
static size_t weights_size(const model_t *m) {
    size_t d = m->dim, l = 4 * (matrix(d, d) + d * 4) + matrix(4 * d, d) + 16 * d + matrix(d, 4 * d) + 4 * d + 4 * d * 4;
    return matrix(m->vocab, d) + matrix(m->maxlen, d) + 2 * d * 4 + m->layers * l + matrix(m->intents, d) + m->intents * 4;
}
const char *brain_open(brain_t *b, const void *pack, size_t size, const brain_host_t *host) {
    memset(b, 0, sizeof *b);
    const uint8_t *p = pack; const uint32_t *h = pack;
    if (!p || ((uintptr_t)p & 3)) return "the pack is not at an address the chip can read";
    if (size < 16 + 8 * S_COUNT || memcmp(p, "BRN1", 4)) return "this is not a brain pack";
    if (h[1] > size || h[1] < 16 + 8 * S_COUNT) return "the pack is cut short";
    if (h[3] != S_COUNT) return "the pack is for another version of the engine";
    if (crc32(p + 12, h[1] - 12) != h[2]) return "the pack is damaged";
    for (int i = 0; i < S_COUNT; i++) {
        uint32_t off = h[4 + 2 * i], len = h[5 + 2 * i];
        if (off & 3 || off > h[1] || len > h[1] - off) return "the pack is damaged";
        b->sec[i].at = p + off; b->sec[i].len = len;
    }
    const model_t *m = AT(model_t, S_MODEL);
    if (b->sec[S_MODEL].len < sizeof *m || !b->sec[S_STR].len || str(b, 0)[b->sec[S_STR].len - 1]) return "the pack is damaged";
    if (!m->heads || m->dim > BRAIN_MAX_DIM || m->dim % m->heads || m->maxlen > BRAIN_MAX_TOKENS || m->intents > BRAIN_MAX_INTENTS || m->intents != (uint32_t)N(route_t, S_ROUTE)
        || m->vocab != (uint32_t)N(uint32_t, S_VOCAB) || m->unk >= m->vocab || m->cls >= m->vocab || weights_size(m) != b->sec[S_WEIGHT].len) return "the pack's model does not fit the engine";
    if (N(set_t, S_SET) != (int)m->intents + L_COUNT || N(set_t, S_SET) > BRAIN_MAX_SETS || N(uint32_t, S_LINE) > BRAIN_MAX_LINES) return "the pack's replies do not fit the engine";
    for (int i = 0; i < N(set_t, S_SET); i++) { set_t s = AT(set_t, S_SET)[i]; if (s.first > (uint32_t)N(uint32_t, S_LINE) || s.count > N(uint32_t, S_LINE) - s.first || (i >= (int)m->intents && !s.count)) return "the pack's replies do not fit the engine"; }
    for (int i = 0; i < N(rule_t, S_RULE); i++) {
        rule_t r = AT(rule_t, S_RULE)[i]; uint32_t n = N(uint32_t, S_RPROG); const uint32_t *g = AT(uint32_t, S_RPROG);
        if (r.off > n || r.len > n - r.off || !r.len || r.len > BRAIN_MAX_PROG || r.intent >= m->intents || g[r.off + r.len - 1] >> 24 != P_END) return "a rule in the pack is damaged";
        for (uint32_t k = 0; k < r.len; k++) { uint32_t op = g[r.off + k] >> 24, a = g[r.off + k] & 0xffffff; if (op > P_END || (op == P_WORD && a >= (uint32_t)N(uint32_t, S_RWORD)) || ((op == P_SPLIT || op == P_JUMP) && a >= r.len)) return "a rule in the pack is damaged"; }
    }
    if (N(uint32_t, S_OWN) != N(owner_t, S_OWNER)) return "the pack is damaged";
    for (int i = 0; i < N(route_t, S_ROUTE); i++) if (AT(route_t, S_ROUTE)[i].what >= DO_COUNT) return "the pack needs a skill this engine does not have";
    for (int i = 0; i < N(quest_t, S_QUEST); i++) { quest_t q = AT(quest_t, S_QUEST)[i]; if (q.first > (uint32_t)N(uint32_t, S_QID) || q.count > N(uint32_t, S_QID) - q.first) return "a fact in the pack is damaged"; }
    for (int i = 0; i < N(uint32_t, S_QID); i++) if (AT(uint32_t, S_QID)[i] >= (uint32_t)N(qword_t, S_QWORD)) return "a fact in the pack is damaged";
    if (host) b->host = *host;
    b->p = p; b->size = h[1]; b->seed = 2463534242u; b->ask = -1;
    return NULL;
}
void brain_forget(brain_t *b) { b->ask = -1; b->named = 0; b->unsure = b->worried = 0; }
const char *brain_info(const brain_t *b, const char *key) {
    for (int i = 0; i < N(pair_t, S_INFO); i++) if (!strcmp(str(b, AT(pair_t, S_INFO)[i].text), key)) return str(b, AT(pair_t, S_INFO)[i].answer);
    return NULL;
}
static uint32_t rnd(brain_t *b, uint32_t n) {
    uint32_t r;
    if (b->host.random) r = b->host.random(b->host.user); else { b->seed ^= b->seed << 13; b->seed ^= b->seed >> 17; b->seed ^= b->seed << 5; r = b->seed; }
    return n ? (uint32_t)((uint64_t)r * n >> 32) : 0;
}

/* ---- words ------------------------------------------------------------------------------------------------- */
static int find_pair(const brain_t *b, int s, const char *w) {           /* sorted by text */
    int lo = 0, hi = N(pair_t, s) - 1;
    while (lo <= hi) { int m = (lo + hi) / 2, c = strcmp(w, str(b, AT(pair_t, s)[m].text)); if (!c) return m; if (c < 0) hi = m - 1; else lo = m + 1; }
    return -1;
}
static void split_words(brain_t *b, const char *s) {
    char one[40]; size_t t = 0; b->nw = 0;
    while (*s && b->nw < BRAIN_MAX_WORDS) {
        int n = 0;
        for (;; s++) {
            unsigned char c = (unsigned char)*s;
            if (c == 0xE2 && (unsigned char)s[1] == 0x80 && (unsigned char)s[2] == 0x99) { c = '\''; s += 2; }
            if (c >= 'A' && c <= 'Z') c += 32;
            if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '\'')) break;
            if (!(c == '\'' && !n) && n < (int)sizeof one - 1) one[n++] = c;
        }
        while (n && one[n - 1] == '\'') n--;
        one[n] = 0;
        if (*s) s++;
        if (!n) continue;
        int k = find_pair(b, S_SAME, one); const char *r = k < 0 ? one : str(b, AT(pair_t, S_SAME)[k].answer);
        while (*r && b->nw < BRAIN_MAX_WORDS) {
            size_t l = strcspn(r, " ");
            if (t + l + 1 > sizeof b->text) return;
            memcpy(b->text + t, r, l); b->text[t + l] = 0; b->w[b->nw++] = b->text + t; t += l + 1; r += l; if (*r) r++;
        }
    }
}
static size_t stem(const char *w, size_t l) { return l > 3 && w[l - 1] == 's' && w[l - 2] != 's' ? l - 1 : l; }     /* dog and dogs count as one */
static int match(const brain_t *b, int j, const char *p) {                /* how many words of a phrase (as far as a comma) are said from word j on: all or 0 */
    int from = j;
    while (*p && *p != ',') {
        size_t l = strcspn(p, " ,"), m;
        if (j >= b->nw || (m = stem(b->w[j], strlen(b->w[j]))) != stem(p, l) || memcmp(b->w[j], p, m)) return 0;
        p += l; if (*p == ' ') p++;
        j++;
    }
    return j - from;
}
static int has(const brain_t *b, const char *phrase) { for (int i = 0, n; i < b->nw; i++) if ((n = match(b, i, phrase))) return n; return 0; }
static int listed(const char *list, const char *w) {                      /* is w one of the words of list? */
    size_t l = strlen(w);
    for (const char *p = list; l && *p; p += strspn(p, " ")) { size_t n = strcspn(p, " "); if (n == l && !memcmp(p, w, l)) return 1; p += n; }
    return 0;
}
/* ---- 1. rules: every path is followed at once, so a rule takes the same small time whatever is said ----------- */
static void reach(const uint32_t *g, int len, uint8_t *on, int pc) {
    int st[BRAIN_MAX_PROG], n = 0; st[n++] = pc;
    while (n) {
        pc = st[--n];
        if (pc >= len || on[pc]) continue;
        on[pc] = 1; uint32_t op = g[pc] >> 24, a = g[pc] & 0xffffff;
        if (op == P_JUMP) { if (!on[a]) st[n++] = a; }
        else if (op == P_SPLIT) { if (n + 2 <= BRAIN_MAX_PROG) { if (!on[a]) st[n++] = a; if (!on[pc + 1]) st[n++] = pc + 1; } }
        else if (op == P_ANY && !on[pc + 1]) st[n++] = pc + 1;
    }
}
static int rules(const brain_t *b) {
    int16_t id[BRAIN_MAX_WORDS]; int nr = N(uint32_t, S_RWORD);
    for (int i = 0; i < b->nw; i++) {
        int lo = 0, hi = nr - 1; id[i] = -1;
        while (lo <= hi) { int m = (lo + hi) / 2, c = strcmp(b->w[i], str(b, AT(uint32_t, S_RWORD)[m])); if (!c) { id[i] = m; break; } if (c < 0) hi = m - 1; else lo = m + 1; }
    }
    for (int r = 0; r < N(rule_t, S_RULE); r++) {
        rule_t R = AT(rule_t, S_RULE)[r]; const uint32_t *g = AT(uint32_t, S_RPROG) + R.off;
        uint8_t now[BRAIN_MAX_PROG] = {0}, next[BRAIN_MAX_PROG];
        reach(g, R.len, now, 0);
        for (int i = 0; i < b->nw; i++) {
            memset(next, 0, R.len);
            for (int pc = 0; pc < (int)R.len; pc++) if (now[pc]) {
                uint32_t op = g[pc] >> 24, a = g[pc] & 0xffffff;
                if (op == P_ANY) reach(g, R.len, next, pc); else if (op == P_WORD && id[i] == (int)a) reach(g, R.len, next, pc + 1);
            }
            memcpy(now, next, R.len);
        }
        if (now[R.len - 1]) return R.intent;
    }
    return -1;
}

/* ---- 2. BERT-tiny: int8 weights, one scale a row -------------------------------------------------------------- */
typedef struct { const float *s; const int8_t *w; int out, in; } mat_t;
static mat_t take(const uint8_t **p, int out, int in) { mat_t m = {(const float *)*p, (const int8_t *)(*p + up4(out * 4)), out, in}; *p += matrix(out, in); return m; }
static const float *takef(const uint8_t **p, int n) { const float *f = (const float *)*p; *p += n * 4; return f; }
static void times(const mat_t *m, const float *bias, const float *x, float *y) {
    for (int o = 0; o < m->out; o++) {
        const int8_t *w = m->w + (size_t)o * m->in; float a = 0, c = 0, d = 0, e = 0;
        for (int i = 0; i + 3 < m->in; i += 4) { a += w[i] * x[i]; c += w[i + 1] * x[i + 1]; d += w[i + 2] * x[i + 2]; e += w[i + 3] * x[i + 3]; }
        y[o] = (a + c + d + e) * m->s[o] + bias[o];
    }
}
static void level(float *x, const float *g, const float *c, int d) {     /* layer norm */
    float m = 0, v = 0;
    for (int i = 0; i < d; i++) m += x[i];
    m /= d;
    for (int i = 0; i < d; i++) v += (x[i] - m) * (x[i] - m);
    v = 1 / sqrtf(v / d + 1e-5f);
    for (int i = 0; i < d; i++) x[i] = (x[i] - m) * v * g[i] + c[i];
}
static int piece(const brain_t *b, const char *s, int l, int inside) {    /* sorted; pieces inside a word start with # # */
    char t[44]; int n = 0;
    if (inside) t[n++] = '#', t[n++] = '#';
    if (l + n >= (int)sizeof t) return -1;
    memcpy(t + n, s, l); t[n + l] = 0;
    int lo = 0, hi = N(uint32_t, S_VOCAB) - 1;
    while (lo <= hi) { int m = (lo + hi) / 2, c = strcmp(t, str(b, AT(uint32_t, S_VOCAB)[m])); if (!c) return m; if (c < 0) hi = m - 1; else lo = m + 1; }
    return -1;
}
static int think(brain_t *b) {
    const model_t *m = AT(model_t, S_MODEL); int d = m->dim, T = 1, tok[BRAIN_MAX_TOKENS]; tok[0] = m->cls;
    for (int i = 0; i < b->nw && T < (int)m->maxlen; i++) {
        int first = T, L = strlen(b->w[i]);
        for (int at = 0; at < L && T < (int)m->maxlen;) {
            int l = L - at, id = -1;
            for (; l > 0; l--) if ((id = piece(b, b->w[i] + at, l, at > 0)) >= 0) break;
            if (id < 0) { T = first; tok[T++] = m->unk; break; }
            tok[T++] = id; at += l;
        }
    }
    const uint8_t *p = b->sec[S_WEIGHT].at;
    mat_t word = take(&p, m->vocab, d), place = take(&p, m->maxlen, d); const float *g = takef(&p, d), *c = takef(&p, d);
    for (int t = 0; t < T; t++) {
        const int8_t *a = word.w + (size_t)tok[t] * d, *e = place.w + (size_t)t * d;
        for (int i = 0; i < d; i++) b->x[t][i] = a[i] * word.s[tok[t]] + e[i] * place.s[t];
        level(b->x[t], g, c, d);
    }
    for (int l = 0; l < (int)m->layers; l++) {
        mat_t Q = take(&p, d, d); const float *qb = takef(&p, d); mat_t K = take(&p, d, d); const float *kb = takef(&p, d);
        mat_t V = take(&p, d, d); const float *vb = takef(&p, d); mat_t O = take(&p, d, d); const float *ob = takef(&p, d);
        mat_t U = take(&p, 4 * d, d); const float *ub = takef(&p, 4 * d); mat_t D = take(&p, d, 4 * d); const float *db = takef(&p, d);
        const float *g1 = takef(&p, d), *c1 = takef(&p, d), *g2 = takef(&p, d), *c2 = takef(&p, d);
        for (int t = 0; t < T; t++) { times(&Q, qb, b->x[t], b->q[t]); times(&K, kb, b->x[t], b->k[t]); times(&V, vb, b->x[t], b->v[t]); }
        int H = m->heads, hd = d / H; float scale = 1 / sqrtf(hd);
        for (int t = 0; t < T; t++) {
            float mix[BRAIN_MAX_DIM] = {0}, y[BRAIN_MAX_DIM], s[BRAIN_MAX_TOKENS];
            for (int h = 0; h < H; h++) {
                float top = -1e30f, sum = 0; int o = h * hd;
                for (int u = 0; u < T; u++) { float z = 0; for (int i = 0; i < hd; i++) z += b->q[t][o + i] * b->k[u][o + i]; s[u] = z * scale; if (s[u] > top) top = s[u]; }
                for (int u = 0; u < T; u++) sum += s[u] = expf(s[u] - top);
                for (int u = 0; u < T; u++) { float z = s[u] / sum; for (int i = 0; i < hd; i++) mix[o + i] += z * b->v[u][o + i]; }
            }
            times(&O, ob, mix, y);
            for (int i = 0; i < d; i++) b->x[t][i] += y[i];
            level(b->x[t], g1, c1, d);
            times(&U, ub, b->x[t], b->wide);
            for (int i = 0; i < 4 * d; i++) { float z = b->wide[i]; b->wide[i] = .5f * z * (1 + tanhf(.7978845608f * (z + .044715f * z * z * z))); }
            times(&D, db, b->wide, y);
            for (int i = 0; i < d; i++) b->x[t][i] += y[i];
            level(b->x[t], g2, c2, d);
        }
    }
    float mean[BRAIN_MAX_DIM] = {0}, top = -1e30f, sum = 0; int best = 0;
    for (int t = 0; t < T; t++) for (int i = 0; i < d; i++) mean[i] += b->x[t][i] / T;
    mat_t W = take(&p, m->intents, d); times(&W, takef(&p, m->intents), mean, b->prob);
    for (int i = 0; i < (int)m->intents; i++) if (b->prob[i] > top) { top = b->prob[i]; best = i; }
    for (int i = 0; i < (int)m->intents; i++) sum += b->prob[i] = expf(b->prob[i] - top);
    for (int i = 0; i < (int)m->intents; i++) b->prob[i] /= sum;
    return best;
}

/* ---- 4. replies ------------------------------------------------------------------------------------------------ */
static void put(brain_t *b, const char *s, int n) { size_t l = strlen(b->out); if (n < 0) n = strlen(s); if (n > (int)(sizeof b->out - 1 - l)) n = sizeof b->out - 1 - l; memcpy(b->out + l, s, n); b->out[l + n] = 0; }
/* A line is a number: her own ones first, as in the pack she was made with, then those that packs brought. */
static int own_lines(const brain_t *b) { return N(uint32_t, S_LINE); }
static const char *line(const brain_t *b, int l) { return l < own_lines(b) ? str(b, AT(uint32_t, S_LINE)[l]) : b->more[l - own_lines(b)].text; }
static int pack_of(const brain_t *b, int l) { return l < own_lines(b) ? -1 : b->more[l - own_lines(b)].pack; }
static int more_line(const brain_t *b, int one_up) { return one_up ? own_lines(b) + one_up - 1 : -1; }
static int first_line(const brain_t *b, int set) { const set_t s = AT(set_t, S_SET)[set]; return s.count ? (int)s.first : more_line(b, b->first[set]); }      /* -1: none */
static int next_line(const brain_t *b, int set, int l) {
    if (l >= own_lines(b)) return more_line(b, b->more[l - own_lines(b)].next);
    const set_t s = AT(set_t, S_SET)[set];
    return l + 1 < (int)(s.first + s.count) ? l + 1 : more_line(b, b->first[set]);
}
static int bit(const uint32_t *m, int l) { return m[l >> 5] >> (l & 31) & 1; }
static void set_bit(uint32_t *m, int l) { m[l >> 5] |= 1u << (l & 31); }
static int choose(brain_t *b, int set, const uint32_t *of) {              /* a line that has not been said since the others were. Packs come before her own ones. of: only these, or NULL */
    int left[2] = {0, 0};
    for (int again = 0; again < 2 && !left[0] && !left[1]; again++) {
        for (int l = first_line(b, set); l >= 0; l = next_line(b, set, l)) {
            if (of && !bit(of, l)) continue;
            if (again) b->used[l >> 5] &= ~(1u << (l & 31));               /* all of them were said: from the start again */
            if (!bit(b->used, l)) left[pack_of(b, l) >= 0]++;
        }
    }
    const int packs = left[1] > 0, ready = b->next[set] - 1; int k = rnd(b, left[packs]), found = first_line(b, set);
    if (ready >= 0 && (!of || bit(of, ready)) && !bit(b->used, ready) && (pack_of(b, ready) >= 0) == packs) return ready;
    for (int l = found; l >= 0; l = next_line(b, set, l)) if ((!of || bit(of, l)) && !bit(b->used, l) && (pack_of(b, l) >= 0) == packs && !k--) return l;
    return found;
}
static void fill(brain_t *b, int l, const char *x, const char *y) {
    b->out[0] = 0;
    for (const char *s = line(b, l); *s;) {
        size_t n = strcspn(s, "{"); put(b, s, n); s += n;
        const char *v = !strncmp(s, "{x}", 3) ? x : !strncmp(s, "{y}", 3) ? y : NULL;
        if (v) { size_t at = strlen(b->out); put(b, v, -1); if ((!at || (at > 1 && strchr(".!?", b->out[at - 2]))) && b->out[at] >= 'a' && b->out[at] <= 'z') b->out[at] -= 32; s += 3; }   /* a capital at the start of a sentence */
        else if (*s) put(b, s++, 1);
    }
}
static void say_one(brain_t *b, int set, const uint32_t *of, const char *x, const char *y) {     /* one of these lines */
    const int l = choose(b, set, of);
    set_bit(b->used, l);
    if (b->next[set] == l + 1) b->next[set] = 0;
    fill(b, l, x, y);
}
static void say2(brain_t *b, int set, const char *x, const char *y) { say_one(b, set, NULL, x, y); }
static void say(brain_t *b, int set, const char *x) { say2(b, set, x, NULL); }
static void own(brain_t *b, int line, const char *x) { say(b, AT(model_t, S_MODEL)->intents + line, x); }
static void own2(brain_t *b, int line, const char *x, const char *y) { say2(b, AT(model_t, S_MODEL)->intents + line, x, y); }

/* ---- packs --------------------------------------------------------------------------------------------------------- */
static int set_called(const brain_t *b, const char *name, size_t n) {      /* the set of an intent, or -1 */
    for (int k = 0; k < N(route_t, S_ROUTE); k++) { const char *s = str(b, AT(route_t, S_ROUTE)[k].name); if (strlen(s) == n && !memcmp(s, name, n)) return k; }
    return -1;
}
static int can_bring(const brain_t *b, int set) { const char *may = brain_info(b, "about"); return may && listed(may, str(b, AT(route_t, S_ROUTE)[set].name)); }
const char *brain_add(brain_t *b, const char *pack, size_t size) {
    size_t at = 0, lines = 0; const char *text; int set = -1; const int p = b->packs;
    if (p == BRAIN_MAX_PACKS) return "she has too many packs";
    if (!topic_good(pack, size)) return "the pack cannot be read";
    while (topic_next(pack, size, &at, &text) == TOPIC_LINE || at < size) lines++;
    if (b->mores + lines + own_lines(b) > BRAIN_MAX_LINES) return "there is too much in the pack";
    b->pack[p].heard = NULL; at = 0;
    for (TopicPart part; (part = topic_next(pack, size, &at, &text)) != TOPIC_END;) {
        if (part == TOPIC_SAYS) b->pack[p].says = text;
        else if (part == TOPIC_ABOUT) b->pack[p].about = text;
        else if (part == TOPIC_HEARD) b->pack[p].heard = text;
        else if (part == TOPIC_LIST) { set = set_called(b, text, strlen(text)); if (set >= 0 && !can_bring(b, set)) set = -1; }   /* a list she does not know is left out */
        else if (set >= 0) {
            b->more[b->mores].text = text; b->more[b->mores].next = 0; b->more[b->mores++].pack = p;
            if (b->last_of[set]) b->more[b->last_of[set] - 1].next = b->mores; else b->first[set] = b->mores;
            b->last_of[set] = b->mores; b->packs_of[set] |= 1u << p;
        }
    }
    b->packs++;
    return NULL;
}
static size_t join(char *to, size_t size, size_t at, const char *s) { const int n = at < size ? snprintf(to + at, size - at, "%s", s) : 0; return at + (n > 0 ? n : 0); }
#define NAMES_MOST 3                                                      /* more than a child can keep in mind */
static uint32_t name_packs(brain_t *b, uint32_t which, int about, char *to, size_t size) {   /* cat, dinosaur and unicorn; about: cats, dinosaurs and unicorns. Of many packs each time some others */
    size_t at = 0; to[0] = 0; which &= (1u << b->packs) - 1;
    for (int left = __builtin_popcount(which); left > NAMES_MOST; left--) {
        uint32_t rest = which;
        for (int k = rnd(b, left); k > 0; k--) rest &= rest - 1;
        which &= ~(rest & -rest);
    }
    const uint32_t named = which;
    for (int p = 0; p < b->packs; p++) {
        if (!(which >> p & 1)) continue;
        which &= ~(1u << p);
        if (at) at = join(to, size, at, which ? ", " : " and ");
        at = join(to, size, at, about ? b->pack[p].about : b->pack[p].says);
    }
    return named;
}
static void say_named(brain_t *b, int set, uint32_t named) {               /* one from these packs; from any when there are none */
    memset(b->of, 0, sizeof b->of);
    for (int l = first_line(b, set); l >= 0; l = next_line(b, set, l)) { const int p = pack_of(b, l); if (p >= 0 && named >> p & 1) set_bit(b->of, l); }
    say_one(b, set, named & b->packs_of[set] ? b->of : NULL, NULL, NULL);
}
void brain_invite(const brain_t *b, int which, char *to, size_t size) {
    if (size) *to = 0;
    for (const char *may = brain_info(b, "about"); which >= 0 && which < b->packs && may && *may; may += strcspn(may, " "), may += strspn(may, " ")) {
        const int set = set_called(b, may, strcspn(may, " "));
        if (set < 0 || !(b->packs_of[set] >> which & 1)) continue;
        snprintf(to, size, "%s about %s", str(b, AT(route_t, S_ROUTE)[set].label), b->pack[which].about);
        return;
    }
}
static uint32_t packs_said(const brain_t *b, uint32_t *word) {            /* which packs were named; word: and by which words, NULL: never mind */
    uint32_t all = 0;
    for (int p = 0; p < b->packs; p++) {
        const char *names[] = {b->pack[p].says, b->pack[p].about, b->pack[p].heard};
        for (int i = 0; i < 3; i++) for (const char *s = names[i]; s && *s; s += strcspn(s, ","), s += strspn(s, ", "))
            for (int j = 0, n; j < b->nw; j++) if ((n = match(b, j, s))) { all |= 1u << p; if (word) while (n) word[j + --n] |= 1u << p; }
    }
    return all;
}

static int asks(const brain_t *b) {                                      /* does the reply end with a question? 'Did you know...?' is not one */
    size_t l = strlen(b->out), i;
    if (!l || b->out[l - 1] != '?') return 0;
    for (i = l - 1; i > 0 && !strchr(".!?", b->out[i - 1]); i--) {}
    while (b->out[i] == ' ') i++;
    for (const char *p = brain_info(b, "not_asking"); p && *p;) { size_t n = strcspn(p, ","); if (!strncmp(b->out + i, p, n)) return 0; p += n; p += strspn(p, ", "); }
    return 1;
}

/* ---- skills ------------------------------------------------------------------------------------------------------ */
static const char *const ONES[] = {"zero", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "eleven", "twelve", "thirteen", "fourteen", "fifteen", "sixteen", "seventeen", "eighteen", "nineteen"};
static const char *const TENS[] = {"", "", "twenty", "thirty", "forty", "fifty", "sixty", "seventy", "eighty", "ninety"};
static const char *const TH[] = {"", "first", "second", "third", "fourth", "fifth", "sixth", "seventh", "eighth", "ninth", "tenth", "eleventh", "twelfth", "thirteenth", "fourteenth", "fifteenth", "sixteenth", "seventeenth", "eighteenth", "nineteenth", "twentieth"};
static void number(long long n, char *o, size_t z) {
    static const struct { long long v; const char *w; } BIG[] = {{1000000000, "billion"}, {1000000, "million"}, {1000, "thousand"}, {100, "hundred"}};
    char t[200];
    if (n < 0) { number(-n, t, sizeof t); snprintf(o, z, "minus %s", t); return; }
    if (n < 20) { snprintf(o, z, "%s", ONES[n]); return; }
    if (n < 100) { if (n % 10) snprintf(o, z, "%s %s", TENS[n / 10], ONES[n % 10]); else snprintf(o, z, "%s", TENS[n / 10]); return; }
    for (int i = 0; i < 4; i++) if (n >= BIG[i].v) {
        char r[200] = ""; number(n / BIG[i].v, t, sizeof t); long long m = n % BIG[i].v; if (m) number(m, r, sizeof r);
        snprintf(o, z, "%s %s%s%s", t, BIG[i].w, m ? m < 100 ? " and " : " " : "", r); return;
    }
}
static void part(long long n, long long of, char *o, size_t z) {          /* less than a whole: two thirds, one half; tiny ones are just less than one */
    long long a = n, b = of; while (b) { long long t = a % b; a = b; b = t; }
    n /= a; of /= a;
    if (of > 20) { snprintf(o, z, "less than one"); return; }
    char t[60]; number(n, t, sizeof t);
    snprintf(o, z, "%s %s%s", t, of == 2 ? "half" : of == 4 ? "quarter" : TH[of], n > 1 ? "s" : "");
}
static void both_ways(long long whole, long long left, long long by, char *o, size_t z) {   /* two and one third, or about two point three three */
    char w[200], p[80], d[300]; number(whole, w, sizeof w); part(left, by, p, sizeof p);
    long long h = (left * 200 + by) / (2 * by), up = whole + h / 100;     /* hundredths, to the nearest */
    int exact = left * 100 % by == 0; h %= 100;
    number(up, d, sizeof d);
    if (h) { snprintf(d + strlen(d), sizeof d - strlen(d), " point %s", ONES[h / 10]); if (h % 10) snprintf(d + strlen(d), sizeof d - strlen(d), " %s", ONES[h % 10]); }
    int named = by <= 20 || strcmp(p, "less than one");
    if (!named && !up && !h) snprintf(o, z, "much less than one");
    else if (!named) snprintf(o, z, "%s%s", exact ? "" : "about ", d);
    else snprintf(o, z, "%s%s%s, or %s%s", whole ? w : "", whole ? " and " : "", p, exact ? "" : "about ", d);
}
static int small(const char *w) {                                         /* one to ninety, or digits */
    for (int i = 0; i < 20; i++) if (!strcmp(w, ONES[i])) return i;
    for (int i = 2; i < 10; i++) if (!strcmp(w, TENS[i])) return i * 10;
    int v = 0, n = 0; for (; w[n] >= '0' && w[n] <= '9' && n < 7; n++) v = v * 10 + w[n] - '0';
    return n && !w[n] ? v : -1;
}
/* 'for' and 'four' sound the same: only the words around them tell which one was said. The pack lists such words; here
   they become numbers where a sum needs one, before anything else looks at the sentence. */
static const char *sounds_like(const brain_t *b, const char *w) {
    const size_t l = strlen(w);
    for (const char *p = brain_info(b, "sounds_like_number"); p && *p;) {  /* for four, to two, ... */
        const size_t n = strcspn(p, " "), m = strcspn(p, ",");
        if (n == l && n < m && !strncmp(p, w, n)) for (int i = 0; i < 20; i++) if (strlen(ONES[i]) == m - n - 1 && !strncmp(ONES[i], p + n + 1, m - n - 1)) return ONES[i];
        p += m; p += strspn(p, ", ");
    }
    return NULL;
}
static int among(const brain_t *b, int i, const char *const *list) { if (i >= 0 && i < b->nw) for (; *list; list++) if (!strcmp(b->w[i], *list)) return 1; return 0; }
static void hear_numbers(brain_t *b) {
    static const char *const BETWEEN[] = {"plus", "minus", "times", "divided", "multiplied", "x", NULL}, *const FIRST[] = {"add", "multiply", "divide", "subtract", NULL};
    static const char *const PART[] = {"half", "double", "twice", NULL}, *const OF[] = {"of", NULL}, *const BY[] = {"by", NULL}, *const JOIN[] = {"and", "to", "with", "by", "from", NULL}, *const TAKE[] = {"take", NULL}, *const AWAY[] = {"away", NULL}, *const COUNT[] = {"count", NULL}, *const UP[] = {"up", NULL}, *const TO[] = {"to", NULL}, *const PLEASE[] = {"please", "is", NULL};
    const char *is[BRAIN_MAX_WORDS]; int numbers = 0, sum = 0, alone = 0, any = 0;
    for (int i = 0; i < b->nw; i++) {
        is[i] = NULL;
        const char *n = sounds_like(b, b->w[i]);
        if (!n) { if (small(b->w[i]) >= 0) numbers++; if (among(b, i, FIRST)) sum = 1; continue; }
        const int next = among(b, i + 1, BETWEEN) || (among(b, i + 1, TAKE) && among(b, i + 2, AWAY));
        const int after = among(b, i - 1, BETWEEN) || among(b, i - 1, FIRST) || (among(b, i - 1, AWAY) && among(b, i - 2, TAKE)) || (among(b, i - 1, BY) && among(b, i - 2, BETWEEN));
        const int joined = sum && i && !is[i - 1] && among(b, i - 1, JOIN);
        const int part = among(b, i - 1, PART) || (among(b, i - 1, OF) && among(b, i - 2, PART));
        const int count = among(b, i - 1, TO) && (among(b, i - 2, COUNT) || (among(b, i - 2, UP) && among(b, i - 3, COUNT)));
        int tens = 0; if (i && (i + 1 == b->nw || next || (sum && among(b, i + 1, JOIN)) || among(b, i + 1, PLEASE))) for (int k = 2; k < 10; k++) tens |= !strcmp(b->w[i - 1], TENS[k]);
        if (!(next || after || joined || part || count || tens)) continue;
        is[i] = n; any = 1; numbers += !tens; alone |= part || count;
    }
    if (any && (numbers > 1 || alone)) for (int i = 0; i < b->nw; i++) if (is[i]) b->w[i] = is[i];   /* one number is no sum: 'a plus for me' */
}
/* A sum with one word that is none ('three miners four', 'mine times two'): the words around it say what belongs there,
   and among those the one that sounds most like it is meant. How alike two words sound is told by their letters: vowels
   are easily mixed up, and so are pairs such as t and d; no list of mistakes is needed. */
static int vowel(char c) { return c && strchr("aeiouy", c) != NULL; }
static float swap(char x, char y) {
    static const char PAIRS[] = "td pb kg fv sz mn ck cs kq vw";
    if (x == y) return 0;
    if (vowel(x) && vowel(y)) return .3f;
    for (const char *p = PAIRS; *p; p += p[2] ? 3 : 2) if ((p[0] == x && p[1] == y) || (p[0] == y && p[1] == x)) return .5f;
    return 1;
}
static float drop(char c) { return c == '\'' ? 0 : vowel(c) || (c && strchr("rhw", c)) ? .5f : 1; }
static float unlike(const char *a, const char *z) {                       /* 0: the same, 1: nothing in common */
    float d[2][24]; const size_t n = strlen(a), m = strlen(z);
    if (!n || !m || n > 23 || m > 23) return 1;
    d[0][0] = 0; for (size_t j = 0; j < m; j++) d[0][j + 1] = d[0][j] + drop(z[j]);
    for (size_t i = 0; i < n; i++) {
        float *was = d[i & 1], *now = d[~i & 1]; now[0] = was[0] + drop(a[i]);
        for (size_t j = 0; j < m; j++) { float c = was[j] + swap(a[i], z[j]); if (was[j + 1] + drop(a[i]) < c) c = was[j + 1] + drop(a[i]); if (now[j] + drop(z[j]) < c) c = now[j] + drop(z[j]); now[j + 1] = c; }
    }
    return d[n & 1][m] / (n > m ? n : m);
}
typedef struct { const char *word; float far, next; } like_t;             /* the best so far, and the second best */
static void closer(like_t *l, const char *heard, const char *word, const char *means) {
    const float f = unlike(heard, word);
    if (f < l->far) { l->next = l->far; l->far = f; l->word = means; } else if (f < l->next) l->next = f;
}
/* a sign may be guessed from further away than a number: only a few signs exist, but a wrong number gives a wrong answer */
static int sure_enough(const like_t *l, float most) { return l->far <= most && l->next - l->far >= .04f; }
static const char *like_number(const char *w) {
    like_t l = {NULL, 1, 1};
    for (int i = 0; i < 20; i++) closer(&l, w, ONES[i], ONES[i]);
    for (int i = 2; i < 10; i++) closer(&l, w, TENS[i], TENS[i]);
    return sure_enough(&l, .15f) ? l.word : NULL;
}
static const char *like_sign(const char *w, int by) {                     /* by: 'by' comes after it */
    like_t l = {NULL, 1, 1};
    if (by) { closer(&l, w, "divided", "divided"); closer(&l, w, "multiplied", "multiplied"); }
    else { closer(&l, w, "plus", "plus"); closer(&l, w, "minus", "minus"); closer(&l, w, "times", "times"); closer(&l, w, "takeaway", "minus"); }
    return sure_enough(&l, .27f) ? l.word : NULL;
}
static int is_number(const brain_t *b, int i) { static const char *const BIG[] = {"hundred", "thousand", "million", NULL}; return i >= 0 && i < b->nw && (small(b->w[i]) >= 0 || among(b, i, BIG)); }
static int maybe_number(const brain_t *b, int i) { return is_number(b, i) || (i >= 0 && i < b->nw && sounds_like(b, b->w[i])); }
static int only_sum(const brain_t *b, int i) {                            /* nothing but numbers from here to the end */
    static const char *const FINE[] = {"please", "and", "jenny", NULL};
    if (!maybe_number(b, i)) return 0;
    for (; i < b->nw; i++) if (!maybe_number(b, i) && !among(b, i, FINE)) return 0;
    return 1;
}
static void hear_sum(brain_t *b) {
    static const char *const SIGN[] = {"plus", "minus", "times", "x", "add", "and", "or", "to", "point", "by", "take", "away", "divided", "multiplied", "time", "less", "subtract", "shared", NULL};
    static const char *const FIRM[] = {"plus", "minus", "times", NULL}, *const DONE[] = {"divided", "multiplied", NULL}, *const BY[] = {"by", NULL}, *const PLEASE[] = {"please", NULL};
    for (int i = 1; i + 1 < b->nw; i++) {                                 /* number, something, number */
        if (!maybe_number(b, i - 1) || is_number(b, i) || among(b, i, SIGN)) continue;
        const char *s = NULL; char two[40]; int took = 1, by = among(b, i + 2, BY) && only_sum(b, i + 3);
        if (among(b, i + 1, BY) && only_sum(b, i + 2)) s = like_sign(b->w[i], 1);
        else if (only_sum(b, i + 1)) s = like_sign(b->w[i], 0);
        else if ((by || only_sum(b, i + 2)) && strlen(b->w[i]) + strlen(b->w[i + 1]) < sizeof two) { strcpy(two, b->w[i]); strcat(two, b->w[i + 1]); s = like_sign(two, by); took = 2; }   /* mine us */
        if (!s) continue;
        b->w[i] = s;
        if (took == 2) { for (int k = i + 1; k + 1 < b->nw; k++) b->w[k] = b->w[k + 1]; b->nw--; }
        hear_numbers(b);                                                  /* 'free miners for': now they can be told */
        return;
    }
    for (int i = 0; i < b->nw; i++) {                                     /* the number before a sign, or the one after it */
        if (is_number(b, i) || among(b, i, SIGN)) continue;
        const int last = i + 1 == b->nw || (i + 2 == b->nw && among(b, i + 1, PLEASE));
        const int before = (among(b, i + 1, FIRM) && only_sum(b, i + 2)) || (among(b, i + 1, DONE) && among(b, i + 2, BY) && only_sum(b, i + 3));
        const int after = last && ((among(b, i - 1, FIRM) && is_number(b, i - 2)) || (among(b, i - 1, BY) && among(b, i - 2, DONE) && is_number(b, i - 3)));
        const char *n = before || after ? like_number(b->w[i]) : NULL;
        if (n) { b->w[i] = n; return; }
    }
}
static int read_number(const brain_t *b, int i, long long *out) {         /* how many words it took */
    int s = i; long long total = 0, now = -1;
    for (; i < b->nw; i++) {
        int v = small(b->w[i]);
        if (v >= 0) { if (now < 0) now = v; else if (now % 100 == 0 && v < 100) now += v; else if (now % 10 == 0 && now % 100 >= 20 && v && v < 10) now += v; else break; }
        else if (!strcmp(b->w[i], "hundred")) { if (now < 0) now = 1; if (now > 99) break; now *= 100; }
        else if (!strcmp(b->w[i], "thousand") || !strcmp(b->w[i], "million")) { if (now < 0) now = 1; if (now > 999) break; total += now * (b->w[i][0] == 't' ? 1000 : 1000000); now = 0; }
        else if (!strcmp(b->w[i], "and") && now >= 100 && now % 100 == 0 && i + 1 < b->nw && small(b->w[i + 1]) >= 0) continue;
        else break;
    }
    if (now < 0) return 0;
    *out = total + now; return i - s;
}
static int maths(brain_t *b) {
    long long n[8], v; char op[8]; int nn = 0, no = 0; char lead = 0, t[260], a[200], r[200];
    if (has(b, "count to") || has(b, "count up to")) {
        int i = 0; while (strcmp(b->w[i], "to")) i++;
        if (read_number(b, i + 1, &v) && v > 0 && v <= 30) { b->out[0] = 0; for (int k = 1; k <= v; k++) { number(k, a, sizeof a); if (k == 1) a[0] -= 32; put(b, a, -1); put(b, k < v ? ", " : ".", -1); } return 1; }
        own(b, L_MATHS_UNKNOWN, NULL); return 0;
    }
    for (int i = 0; i < b->nw;) {
        const char *w = b->w[i], *nx = i + 1 < b->nw ? b->w[i + 1] : ""; int k = read_number(b, i, &v); char o = 0; int step = 1;
        if (k) { if (nn != no || nn == 8) { nn = 99; break; } n[nn++] = v; i += k; continue; }
        if (!strcmp(w, "double") || !strcmp(w, "half") || !strcmp(w, "twice")) {
            int j = i + 1; while (j < b->nw && (!strcmp(b->w[j], "of") || !strcmp(b->w[j], "a"))) j++;
            k = read_number(b, j, &v); if (!k || nn) { nn = 99; break; }
            n[0] = v; n[1] = 2; op[0] = w[0] == 'h' ? '/' : '*'; nn = 2; no = 1; i = j + k; continue;
        }
        if (!strcmp(w, "plus") || !strcmp(w, "add") || !strcmp(w, "adding") || !strcmp(w, "added")) o = '+';
        else if (!strcmp(w, "minus") || !strcmp(w, "subtract") || !strcmp(w, "less")) o = '-';
        else if (!strcmp(w, "take") && !strcmp(nx, "away")) o = '-', step = 2;
        else if (!strcmp(w, "times") || !strcmp(w, "multiply") || !strcmp(w, "multiplied") || !strcmp(w, "x") || (!strcmp(w, "time") && nn == no + 1)) o = '*';
        else if (!strcmp(w, "divided") || !strcmp(w, "divide") || !strcmp(w, "shared")) o = '/';
        else if (!strcmp(w, "and") || !strcmp(w, "by") || !strcmp(w, "with") || !strcmp(w, "to")) o = '&';
        else if (nn && nn == no + 1 && (!strcmp(w, "have") || !strcmp(w, "eat") || !strcmp(w, "get") || !strcmp(w, "lose") || !strcmp(w, "find"))) { nn = 99; break; }   /* a story sum: say so, never guess */
        if (o == '&') { if (nn == no + 1 && nn < 8 && i + 1 < b->nw) { long long q; if (read_number(b, i + 1, &q)) { if (!lead && strcmp(w, "and") && strcmp(w, "with")) { nn = 99; break; } op[no++] = lead ? lead : '+'; } } }   /* by, to: of what? never guess */
        else if (o) { if (!nn) lead = o; else if (nn == no + 1 && no < 7) op[no++] = o; else { nn = 99; break; } }
        i += step;
    }
    
    if (nn > 8 || nn < 2 || no != nn - 1) { own(b, L_MATHS_UNKNOWN, NULL); return 0; }
    long long left = 0, by = 0; int whole = 1;
    static const char *const W[] = {"plus", "minus", "times", "divided by"};
    t[0] = 0;
    for (int i = 0; i < nn; i++) { number(n[i], a, sizeof a); size_t l = strlen(t); if (l + strlen(a) + 20 > sizeof t) { own(b, L_MATHS_UNKNOWN, NULL); return 0; } snprintf(t + l, sizeof t - l, "%s%s%s%s", i ? " " : "", i ? W[strchr("+-*/", op[i - 1]) - "+-*/"] : "", i ? " " : "", a); }
    for (int i = 0; i < no;) {                                            /* times and divide first */
        if (op[i] != '*' && op[i] != '/') { i++; continue; }
        if (op[i] == '/' && !n[i + 1]) { own(b, L_ZERO, NULL); return 1; }
        if (op[i] == '/') { if (n[i] % n[i + 1]) { if (no > 1) whole = 0; left = n[i] % n[i + 1]; by = n[i + 1]; } n[i] /= n[i + 1]; } else n[i] *= n[i + 1];
        if (n[i] > 999999999999LL) whole = 0;
        for (int k = i + 1; k < nn - 1; k++) { n[k] = n[k + 1]; op[k - 1] = op[k]; }
        nn--; no--; if (!whole) break;
    }
    if (!whole) { own(b, L_MATHS_UNKNOWN, NULL); return 0; }
    for (int i = 0; i < no; i++) n[0] += op[i] == '+' ? n[i + 1] : -n[i + 1];
    number(n[0], r, sizeof r); t[0] -= 32;
    if (left) both_ways(n[0], left, by, r, sizeof r);
    char f[600]; snprintf(f, sizeof f, "%s is %s", t, r);
    own(b, L_MATHS, f); return 1;
}
static int spelling(brain_t *b) {
    static const char *const MARK[] = {"spell", "spelling", "spelled", "spelt", "of", "write", "in", "word", "is"}, *const SKIP[] = {"for", "me", "please", "the", "word", "of", "a", "you", "do", "i", "to", "how", "is", "spelled", "spelt"};
    int at = -1;
    for (int i = 0; i < b->nw; i++) for (int k = 0; k < 9; k++) if (!strcmp(b->w[i], MARK[k]) && i + 1 < b->nw) {
        int j = i + 1, skip = 1;
        for (; j < b->nw && skip; j += skip) { skip = 0; for (int s = 0; s < 15; s++) skip |= !strcmp(b->w[j], SKIP[s]); }
        if (!skip && (j < b->nw)) at = j;
    }
    if (at < 0) { own(b, L_SPELLING_UNKNOWN, NULL); return 0; }
    char t[200]; const char *w = b->w[at]; int n = snprintf(t, sizeof t, "%c%s is spelled ", w[0] >= 'a' ? w[0] - 32 : w[0], w + 1);
    for (int i = 0, first = 1; w[i] && n < (int)sizeof t - 8; i++) if (w[i] != '\'') { n += snprintf(t + n, sizeof t - n, "%s%c", first ? "" : ", ", w[i] >= 'a' ? w[i] - 32 : w[i]); first = 0; }
    own(b, L_SPELLING, t); return 1;
}
static void when(brain_t *b, int date) {
    static const char *const DAY[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"},
        *const MON[] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};
    brain_clock_t c; char t[100], m[40];
    if (!b->host.clock || !b->host.clock(b->host.user, &c) || c.month < 1 || c.month > 12 || c.day < 1 || c.day > 31 || c.weekday < 0 || c.weekday > 6 || c.hour < 0 || c.hour > 23 || c.minute < 0 || c.minute > 59) { own(b, L_NO_CLOCK, NULL); return; }
    if (date) {
        if (c.day <= 20) snprintf(m, sizeof m, "%s", TH[c.day]); else if (c.day == 30) snprintf(m, sizeof m, "thirtieth"); else snprintf(m, sizeof m, "%s %s", TENS[c.day / 10], TH[c.day % 10]);
        snprintf(t, sizeof t, "%s, the %s of %s", DAY[c.weekday], m, MON[c.month - 1]); own(b, L_DATE, t); return;
    }
    const char *part = c.hour < 12 ? "in the morning" : c.hour < 17 ? "in the afternoon" : c.hour < 21 ? "in the evening" : "at night";
    number(c.minute, m, sizeof m);
    if (!c.minute) snprintf(t, sizeof t, "%s o'clock %s", ONES[(c.hour + 11) % 12 + 1], part); else snprintf(t, sizeof t, "%s %s%s %s", ONES[(c.hour + 11) % 12 + 1], c.minute < 10 ? "oh " : "", m, part);
    own(b, L_TIME, t);
}
static void animal(brain_t *b) {
    char one[40];
    for (int i = 0; i < b->nw; i++) {
        int k = find_pair(b, S_ANIMAL, b->w[i]); size_t l = strlen(b->w[i]);
        if (k < 0 && l > 2 && l < sizeof one && b->w[i][l - 1] == 's') { memcpy(one, b->w[i], l - 1); one[l - 1] = 0; k = find_pair(b, S_ANIMAL, one); }
        if (k >= 0) { own(b, L_ANIMAL, str(b, AT(pair_t, S_ANIMAL)[k].answer)); return; }
    }
    if (has(b, "a") || has(b, "the")) if (!has(b, "an animal") && !has(b, "animal noise") && !has(b, "animal sound")) { own(b, L_ANIMAL_UNKNOWN, NULL); return; }
    own(b, L_ANIMAL, str(b, AT(pair_t, S_ANIMAL)[rnd(b, N(pair_t, S_ANIMAL))].answer));
}
/* ---- facts: a checked answer when the question is really the same one, never a guess ------------------------------- */
static int fact_word(const brain_t *b, const char *w) {                   /* dog and dogs count as one; 0 = no fact has it */
    char one[40]; size_t l = strlen(w), k = stem(w, l); const qword_t *q = AT(qword_t, S_QWORD);
    if (l >= sizeof one) return 0;
    memcpy(one, w, k); one[k] = 0;
    int lo = 1, hi = N(qword_t, S_QWORD) - 1;
    while (lo <= hi) { int m = (lo + hi) / 2, c = strcmp(one, str(b, q[m].word)); if (!c) return m; if (c < 0) hi = m - 1; else lo = m + 1; }
    return 0;
}
static float fact(const brain_t *b, const char **answer) {
    const qword_t *q = AT(qword_t, S_QWORD); uint32_t mine[BRAIN_MAX_WORDS]; float best = 0, said = 0; int n = b->nw, asked = 0; *answer = NULL;
    for (int i = 0; i < n; i++) { mine[i] = fact_word(b, b->w[i]); said += q[mine[i]].weight; asked += q[mine[i]].asks; }
    for (int f = 0; f < N(quest_t, S_QUEST); f++) {
        quest_t Q = AT(quest_t, S_QUEST)[f]; const uint32_t *w = AT(uint32_t, S_QID) + Q.first; uint64_t hit = 0; float both = 0, all = said; int ask = 0, ok = 1;
        for (uint32_t k = 0; k < Q.count && ok; k++) {
            int i = 0; while (i < n && (mine[i] != w[k] || hit >> i & 1)) i++;
            if (i < n) { hit |= 1ull << i; both += q[w[k]].weight; ask += q[w[k]].asks; } else { all += q[w[k]].weight; if (q[w[k]].asks) ok = 0; }   /* how is never why */
        }
        if (ok && ask == asked && all > 0 && both / all > best) { best = both / all; *answer = str(b, Q.answer); }
    }
    return best;
}

static int tells(const brain_t *b, const char *w, int intent) {           /* is it a word that this intent's examples use, little words apart? */
    int lo = 0, hi = N(uint32_t, S_OWN) - 1;
    while (lo <= hi) {
        int m = (lo + hi) / 2, c = strcmp(w, str(b, AT(uint32_t, S_OWN)[m]));
        if (!c) { owner_t o = AT(owner_t, S_OWNER)[m]; return (intent < 32 ? o.lo >> intent : o.hi >> (intent - 32)) & 1; }
        if (c < 0) hi = m - 1; else lo = m + 1;
    }
    return 0;
}
static int own_word(const brain_t *b, int intent) { for (int i = 0; i < b->nw; i++) if (tells(b, b->w[i], intent)) return 1; return 0; }
/* ---- what a joke or a fact should be about ----------------------------------------------------------------------------- */
static int mentions(const char *s, const char *w) {                       /* is w a word of this text? Capitals and dog or dogs do not matter */
    const size_t n = stem(w, strlen(w));
    char one[40];
    while (*s) {
        size_t l = 0;
        for (; (*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') || (*s >= '0' && *s <= '9') || *s == '\''; s++) if (l < sizeof one) one[l++] = *s >= 'A' && *s <= 'Z' ? *s + 32 : *s;
        if (l > 2 && one[l - 2] == '\'' && one[l - 1] == 's') l -= 2;      /* a cat's favourite colour */
        if (l && l < sizeof one && stem(one, l) == n && !memcmp(one, w, n)) return 1;
        if (*s) s++;
    }
    return 0;
}
static const char *many(const brain_t *b, const char *name) {             /* joke: jokes, fun_fact: facts */
    const char *s = brain_info(b, "plurals"); const size_t n = strlen(name);
    for (; s && *s; s += strcspn(s, ","), s += strspn(s, ", ")) if (!strncmp(s, name, n) && s[n] == ' ') return s + n + 1;
    return NULL;
}
static void say_about(brain_t *b, int intent) {                           /* 'a fact about dinosaurs' gets one about dinosaurs, or hears what she has instead */
    const char *name = str(b, AT(route_t, S_ROUTE)[intent].name), *label = str(b, AT(route_t, S_ROUTE)[intent].label), *no_topic = brain_info(b, "no_topic"), *plural = many(b, name);
    if (!can_bring(b, intent)) {
        say(b, intent, NULL);
        const char *tells = brain_info(b, "tells_packs");
        if (b->packs && tells && listed(tells, name)) {                    /* 'what can you do?' */
            char mine[BRAIN_REPLY], names[400]; strcpy(mine, b->out); name_packs(b, ~0u, 1, names, sizeof names); own(b, L_KNOWS, names);
            if (strlen(mine) + 1 + strlen(b->out) < sizeof b->out) { strcat(strcat(b->out, " "), mine); } else strcpy(b->out, mine);
        }
        return;
    }
    uint32_t of_pack[BRAIN_MAX_WORDS] = {0}, in_pack[BRAIN_MAX_WORDS]; packs_said(b, of_pack);
    int from = 0, named = 0, topics = 0, all = 0, most = 0; const char *topic[BRAIN_MAX_WORDS];
    char kinds[40]; const size_t k = plural ? strcspn(plural, ",") : 0; snprintf(kinds, sizeof kinds, "%.*s", k < sizeof kinds ? (int)k : 0, plural ? plural : "");
    for (int i = 0; i < b->nw; i++) if (!strcmp(b->w[i], "about")) from = i + 1, named = 1;
    for (int l = first_line(b, intent); l >= 0; l = next_line(b, intent, l)) all++;
    for (int i = from, before = -1; i < b->nw; i++) {
        const char *w = b->w[i]; const int small = listed(brain_info(b, "small_words"), w) || (no_topic && listed(no_topic, w));
        if ((listed(label, w) && !small) || !strcmp(w, kinds)) { if (before == i - 1 && before >= 0) named = 1; continue; }   /* 'a dog joke' */
        if (!of_pack[i]) {
            if (small) continue;
            int in = 0; for (int l = first_line(b, intent); l >= 0; l = next_line(b, intent, l)) in += mentions(line(b, l), w);
            if (in * 3 > all && all > 3) continue;                         /* a word most of them have says nothing about any of them */
        }
        in_pack[topics] = of_pack[i]; topic[topics++] = w; before = i;
    }
    memset(b->of, 0, sizeof b->of);
    for (int pass = 0; pass < 2 && topics; pass++)                          /* first how well the best ones fit, then which they are */
        for (int l = first_line(b, intent); l >= 0; l = next_line(b, intent, l)) {
            const int p = pack_of(b, l); int hits = 0;
            for (int i = 0; i < topics; i++) hits += (p >= 0 && in_pack[i] >> p & 1) || mentions(line(b, l), topic[i]);
            if (!pass) { if (hits > most) most = hits; } else if (hits && hits == most) set_bit(b->of, l);
        }
    if (most) { say_one(b, intent, b->of, NULL, NULL); return; }
    const char *facts = brain_info(b, "about_facts");
    if (topics && facts && listed(facts, name)) {                          /* an answer she knows may be about it */
        const quest_t *Q = AT(quest_t, S_QUEST); const char *pick = NULL; uint32_t seen = 0;
        for (int f = 0; f < N(quest_t, S_QUEST); f++) {
            const char *a = str(b, Q[f].answer); int hit = 0;
            for (uint32_t k = 0; k < Q[f].count; k++) for (int i = 0; i < topics; i++) hit |= AT(uint32_t, S_QID)[Q[f].first + k] == (uint32_t)fact_word(b, topic[i]) && fact_word(b, topic[i]) && mentions(a, topic[i]);
            if (hit && a != pick && !rnd(b, ++seen)) pick = a;
        }
        if (pick) { b->out[0] = 0; put(b, pick, -1); return; }
    }
    if (!named || !topics) { say(b, intent, NULL); return; }
    if (b->packs_of[intent] && kinds[0]) {                                 /* 'I only know cat and dinosaur jokes. Would you like one?' */
        char names[400]; const uint32_t named = name_packs(b, b->packs_of[intent], 0, names, sizeof names);
        own2(b, L_ONLY, names, kinds); b->ask = intent; b->named = named; return;
    }
    char none[200]; own(b, L_ABOUT_UNKNOWN, NULL); snprintf(none, sizeof none, "%s", b->out);
    say(b, intent, NULL);
    size_t l = strlen(none), z = strlen(b->out);
    if (l + 1 + z < sizeof b->out) { memmove(b->out + l + 1, b->out, z + 1); memcpy(b->out, none, l); b->out[l] = ' '; }
}
int brain_next(brain_t *b, int which, char *to, size_t size) {
    const char *asked = brain_info(b, "about"); int found = -1;           /* what the pack says children ask her to tell */
    for (; found < 0 && asked && *asked; asked += strcspn(asked, " "), asked += strspn(asked, " ")) {
        const size_t l = strcspn(asked, " ");
        for (int k = 0; k < N(route_t, S_ROUTE) && found < 0; k++) { const char *name = str(b, AT(route_t, S_ROUTE)[k].name); if (strlen(name) == l && !memcmp(name, asked, l) && first_line(b, k) >= 0 && which-- == 0) found = k; }
    }
    if (found < 0 || !size) return 0;
    char kept[BRAIN_REPLY]; memcpy(kept, b->out, sizeof kept);
    const int l = choose(b, found, NULL);
    b->next[found] = l + 1;
    fill(b, l, NULL, NULL);
    const int whole = strlen(b->out) < size;
    if (whole) strcpy(to, b->out);
    memcpy(b->out, kept, sizeof kept);
    return whole;
}
static int tell_me(brain_t *b) {                                           /* 'tell me about dinosaurs' is no question, and a pack may have something about them */
    const char *facts = brain_info(b, "about_facts"), *why = brain_info(b, "question_words");
    const int set = facts ? set_called(b, facts, strcspn(facts, " ")) : -1;
    if (set < 0 || !(packs_said(b, NULL) & b->packs_of[set])) return 0;
    for (int i = 0; i < b->nw; i++) if (why && listed(why, b->w[i])) return 0;
    say_about(b, set);
    return 1;
}
/* ---- 3. the router ------------------------------------------------------------------------------------------------- */
static void act(brain_t *b, int intent, brain_result_t *r) {
    const route_t *R = AT(route_t, S_ROUTE) + intent; const char *a;
    r->intent = str(b, R->name); r->act = BRAIN_SPEAK; b->unsure = 0;
    const int offered = b->ask; const uint32_t named = b->named; b->ask = -1; b->named = 0;
    switch (R->what) {
        case DO_STOP: r->act = BRAIN_STOP; b->out[0] = 0; break;
        case DO_FACTS: if (fact(b, &a) >= AT(model_t, S_MODEL)->fact && a) { b->out[0] = 0; put(b, a, -1); } else if (!tell_me(b)) own(b, L_FACT_UNKNOWN, NULL); break;
        case DO_MATHS: maths(b); break;
        case DO_SPELLING: spelling(b); break;
        case DO_TIME: when(b, 0); break;
        case DO_DATE: when(b, 1); break;
        case DO_DICE: own(b, L_DICE, ONES[1 + rnd(b, 6)]); break;
        case DO_COIN: own(b, L_COIN, rnd(b, 2) ? "heads" : "tails"); break;
        case DO_ANIMAL: animal(b); break;
        case DO_REPEAT: if (b->last[0]) strcpy(b->out, b->last); else own(b, L_NOTHING, NULL); break;
        case DO_LOUDER: own(b, b->host.volume && !b->host.volume(b->host.user, 1) ? L_LOUDEST : L_LOUDER, NULL); break;
        case DO_QUIETER: own(b, b->host.volume && !b->host.volume(b->host.user, -1) ? L_QUIETEST : L_QUIETER, NULL); break;
        case DO_YES:
            if (offered >= 0 && can_bring(b, offered) && !(packs_said(b, NULL) & b->packs_of[offered])) { r->intent = str(b, AT(route_t, S_ROUTE)[offered].name); say_named(b, offered, named); }   /* 'yes, go on' names no topic */
            else if (offered >= 0) act(b, offered, r);
            else own(b, L_YES, NULL);
            break;
        case DO_NO: own(b, L_NO, NULL); break;
        default: say_about(b, intent);
    }
}
brain_result_t brain_hear(brain_t *b, const char *said) {
    brain_result_t r = {.act = BRAIN_QUIET, .reply = b->out}; const model_t *m = AT(model_t, S_MODEL); const char *a;
    b->out[0] = 0; split_words(b, said ? said : ""); hear_numbers(b); hear_sum(b);
    if (!b->nw) return r;
    int strict = b->open && !b->worried;                                  /* it may be the television: only what fits as an answer counts */
    if (strict && b->nw > (int)m->answer_words) return r;
    int i = rules(b);
    if (i >= 0) { r.by = BRAIN_BY_RULE; r.sure = 1; }
    if (i < 0) {
        float f = fact(b, &a);
        if (f >= m->sure_fact && a) for (int k = 0; k < N(route_t, S_ROUTE); k++) if (AT(route_t, S_ROUTE)[k].what == DO_FACTS) { i = k; r.by = BRAIN_BY_FACT; r.sure = f; }
    }
    if (i < 0) {
        int g = think(b); const route_t *R = AT(route_t, S_ROUTE);
        r.by = BRAIN_BY_MODEL; r.guess = str(b, R[g].name); r.sure = b->prob[g]; i = r.sure >= m->sure ? g : -1;
        int care = -1;                                                   /* the likeliest of those that must not be missed */
        for (int k = 0; k < N(route_t, S_ROUTE); k++) if (R[k].sure > 0 && b->prob[k] >= R[k].sure && (care < 0 || b->prob[k] > b->prob[care])) care = k;
        if (care >= 0) { i = b->nw > 3 || (own_word(b, care) && (b->nw > 2 || b->prob[care] >= m->sure_alone)) ? care : -1; r.sure = b->prob[care]; }      /* 'my dad' or 'water' alone is no alarm: it asks */
        float worry = 0; const char *W = brain_info(b, "worries");        /* might it be something bad? Then ask kindly, rather than 'say that again' */
        for (int k = 0; W && k < N(route_t, S_ROUTE); k++) if (listed(W, str(b, R[k].name))) worry += b->prob[k];
        if (care < 0 && worry < m->worry && (i < 0 || b->nw <= 4) && b->ask >= 0 && can_bring(b, b->ask) && packs_said(b, NULL) & b->packs_of[b->ask]) { i = b->ask; r.by = BRAIN_BY_RULE; r.sure = 1; }   /* 'would you like one?' 'A dinosaur one!' */
        if (i < 0) {
            if (strict && worry < m->worry) return r;
            r.act = BRAIN_SPEAK; b->ask = -1; b->named = 0;
            if (worry >= m->worry) { own(b, L_ARE_YOU_OK, NULL); r.worried = 1; }
            else if (r.sure >= m->maybe && str(b, R[g].label)[0]) { b->ask = g; own(b, L_ASK, str(b, R[g].label)); }
            else own(b, b->unsure ? L_UNSURE_AGAIN : L_UNSURE, NULL);
            b->unsure++; goto done;
        }
    }
    if (strict && r.by == BRAIN_BY_MODEL && !strcmp(str(b, AT(route_t, S_ROUTE)[i].name), "other")) return r;
    if (strict && r.by == BRAIN_BY_MODEL && AT(route_t, S_ROUTE)[i].what == DO_FACTS && fact(b, &a) < m->fact) return r;
    act(b, i, &r);
done:
    if (r.act == BRAIN_SPEAK) { strcpy(b->last, b->out); r.asks = r.worried || asks(b); }
    b->worried = r.worried;
    return r;
}
brain_result_t brain_hear_answer(brain_t *b, const char *said) { b->open = 1; brain_result_t r = brain_hear(b, said); b->open = 0; return r; }
