#define _GNU_SOURCE
#include "lang.h"

#include <ctype.h>
#include <dirent.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

enum {
    ESCAPE = 25, ESCAPE_BYTES = 4,  // a colour of the engine
    BUCKETS = 4096, CACHE = 1024, ANSWERS = 16384, GRAVES = 16, MAX_TEXT = 16384, MAX_PHRASE = 512,
    MAX_CAPTURES = 10, MAX_SEGMENTS = 160, MAX_COLORS = 200, RUN_EXACT = 8, RUN_PATTERN = 4
};
enum { S_TEXT, S_PATTERNS, S_NOUNS, S_ADJ, S_KINDS, S_VERBS, S_WORDS, S_PHRASES, S_TAILS, S_CLAUSES, S_ARTICLES, S_RULES, S_JOINS, S_COUNT };
static const char *const sectionNames[S_COUNT] = {"text", "patterns", "nouns", "adj", "kinds", "verbs", "words", "phrases", "tails", "clauses", "articles", "rules", "joins"};

enum { ANIMATE, MASCULINE, FEMININE, NEUTER, PLURAL, FEMININE_PLURAL };  // letters a m f n p in the file, the last one pf
enum { NOMINATIVE, GENITIVE, ACCUSATIVE, CASES };

typedef struct Entry { struct Entry *next; int section; const char *key, *value; } Entry;
typedef struct { const char *en, *out, *needle; int needleLen; } Pattern;
typedef struct { Pattern *items; int count; } PatternList;

typedef struct {
    char form[CASES][MAX_PHRASE];
    int gender;
} Phrase;

typedef struct { const char *at; int len; char kind; } Capture;

static char *data;
static char code[16] = "en", name[48] = "English";
static Entry *buckets[BUCKETS];
static PatternList lists[S_COUNT];
static struct { char *key, *value; } cache[CACHE];
static void *graves[GRAVES];
static int grave;
static void (*reportMissing)(const char *);

static bool translatePhrase(const char *s, int len, char *out, int size, int depth);

// --- file -------------------------------------------------------------------------------------

static unsigned hashOf(int section, const char *s, int len) {
    unsigned h = 2166136261u ^ (unsigned)section;
    for (int i = 0; i < len; i++) h = (h ^ (unsigned)tolower((unsigned char)s[i])) * 16777619u;
    return h;
}

static const Entry *find(int section, const char *s, int len) {
    for (const Entry *e = buckets[hashOf(section, s, len) % BUCKETS]; e; e = e->next)
        if (e->section == section && !strncasecmp(e->key, s, (size_t)len) && !e->key[len]) return e;
    return NULL;
}

static void unescape(char *s) {
    char *to = s;
    for (; *s; s++) {
        if (*s == '\\' && s[1] == 'n') { *to++ = '\n'; s++; }
        else *to++ = *s;
    }
    *to = 0;
}

// The longest piece of plain text; a text without it cannot match.
static void setNeedle(Pattern *p) {
    const char *start = p->en;
    int depth = 0;
    for (const char *c = p->en;; c++) {
        if (!*c || *c == '{' || *c == '<') {
            // the first letter may differ in case
            const char *from = start == p->en && start < c ? start + 1 : start;
            if (!depth && c - from > p->needleLen) { p->needle = from; p->needleLen = (int)(c - from); }
            if (!*c) break;
            depth++;
        } else if (*c == '}' || *c == '>') {
            depth--;
            start = c + 1;
        }
    }
}

static void clear(void) {
    for (int i = 0; i < BUCKETS; i++) {
        for (Entry *e = buckets[i], *next; e; e = next) { next = e->next; free(e); }
        buckets[i] = NULL;
    }
    for (int i = 0; i < S_COUNT; i++) { free(lists[i].items); lists[i] = (PatternList){NULL, 0}; }
    for (int i = 0; i < CACHE; i++) { free(cache[i].key); free(cache[i].value); cache[i].key = cache[i].value = NULL; }
    free(data);
    data = NULL;
    strcpy(code, "en");
    strcpy(name, "English");
}

static void addLine(int section, char *line) {
    char *tab = strchr(line, '\t');
    if (!tab) return;
    *tab = 0;
    unescape(line);
    unescape(tab + 1);
    if (section == S_PATTERNS || section == S_TAILS || section == S_CLAUSES || section == S_JOINS || (section == S_PHRASES && strpbrk(line, "<{"))) {
        PatternList *l = &lists[section];
        if (l->count % 64 == 0) {
            Pattern *more = realloc(l->items, (size_t)(l->count + 64) * sizeof *more);
            if (!more) return;
            l->items = more;
        }
        Pattern *p = &l->items[l->count++];
        *p = (Pattern){line, tab + 1, NULL, 0};
        setNeedle(p);
        return;
    }
    Entry *e = malloc(sizeof *e);
    if (!e) return;
    Entry **b = &buckets[hashOf(section, line, (int)strlen(line)) % BUCKETS];
    *e = (Entry){*b, section, line, tab + 1};
    *b = e;
}

bool langLoad(const char *directory, const char *wanted) {
    clear();
    if (!strcmp(wanted, "en")) return true;
    if (strlen(wanted) >= sizeof code || strpbrk(wanted, "/.")) return false;
    char path[512];
    snprintf(path, sizeof path, "%s/%s.lang", directory, wanted);
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    rewind(f);
    data = n > 0 ? malloc((size_t)n + 1) : NULL;
    const bool read = data && fread(data, 1, (size_t)n, f) == (size_t)n;
    fclose(f);
    if (!read) { clear(); return false; }
    data[n] = 0;
    if (data[0] == '#') snprintf(name, sizeof name, "%.*s", (int)strcspn(data + 2, "\r\n"), data + 2);  // the first line
    int section = -1;
    for (char *line = data, *next; line && *line; line = next) {
        next = strchr(line, '\n');
        if (next) *next++ = 0;
        line[strcspn(line, "\r")] = 0;
        if (*line == '#' || !*line) continue;
        char *end = strchr(line, ']');
        if (*line == '[' && end && !end[1]) {
            *end = 0;
            section = -1;
            for (int i = 0; i < S_COUNT; i++) if (!strcmp(line + 1, sectionNames[i])) section = i;
        } else if (section >= 0) {
            addLine(section, line);
        }
    }
    strcpy(code, wanted);
    return true;
}

const char *langCode(void) { return code; }
const char *langName(void) { return name; }

static int byCode(const void *a, const void *b) { return strcmp(((const Language *)a)->code, ((const Language *)b)->code); }

int langList(const char *directory, Language *out, int most) {
    if (most < 1) return 0;
    int count = 1;
    strcpy(out[0].code, "en");
    strcpy(out[0].name, "English");
    DIR *d = opendir(directory);
    for (struct dirent *e; d && count < most && (e = readdir(d));) {
        const size_t n = strcspn(e->d_name, ".");
        if (!n || n >= sizeof out[0].code || strcmp(e->d_name + n, ".lang")) continue;
        char path[512], line[64] = "";
        snprintf(path, sizeof path, "%s/%s", directory, e->d_name);
        FILE *f = fopen(path, "rb");
        if (!f) continue;
        Language *l = &out[count++];
        snprintf(l->code, sizeof l->code, "%.*s", (int)n, e->d_name);
        const bool named = fgets(line, sizeof line, f) && !strncmp(line, "# ", 2);
        line[strcspn(line, "\r\n")] = 0;
        snprintf(l->name, sizeof l->name, "%.40s", named ? line + 2 : l->code);
        fclose(f);
    }
    if (d) closedir(d);
    qsort(out, (size_t)count, sizeof *out, byCode);
    return count;
}

void langReportMissing(void (*report)(const char *)) { reportMissing = report; }

// --- small helpers ----------------------------------------------------------------------------

static void append(char *out, int size, const char *s, int len) {
    int n = (int)strlen(out);
    if (len > size - 1 - n) {
        len = size - 1 - n;
        while (len > 0 && ((unsigned char)s[len] & 0xC0) == 0x80) len--;  // whole characters only
    }
    if (len <= 0) return;
    memcpy(out + n, s, (size_t)len);
    out[n + len] = 0;
}

static void appendText(char *out, int size, const char *s) { append(out, size, s, (int)strlen(s)); }

// The i-th part of a list divided by `by`; an empty or missing part gives NULL.
static const char *part(const char *s, char by, int i, int *len) {
    for (; i > 0; i--) {
        s = strchr(s, by);
        if (!s) return NULL;
        s++;
    }
    const char *end = strchr(s, by);
    *len = end ? (int)(end - s) : (int)strlen(s);
    return *len ? s : NULL;
}

// Capital letters of Latin languages: ASCII, the Latin-1 block and the pairs of Latin Extended-A.
void langCapital(char *s) {
    unsigned char *u = (unsigned char *)s;
    if (u[0] >= 'a' && u[0] <= 'z') u[0] = (unsigned char)(u[0] - 32);
    else if (u[0] == 0xC3 && u[1] >= 0xA0 && u[1] != 0xB7 && u[1] != 0xBF) u[1] = (unsigned char)(u[1] - 32);
    else if (u[0] == 0xC4 || u[0] == 0xC5) {
        const int c = (u[0] & 0x1F) << 6 | (u[1] & 0x3F);
        const bool oddUpper = (c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E);
        if (c != 0x131 && c != 0x138 && c != 0x149 && c != 0x17F && (oddUpper ? !(c & 1) : c & 1)) {
            u[0] = (unsigned char)(0xC0 | (c - 1) >> 6);
            u[1] = (unsigned char)(0x80 | ((c - 1) & 0x3F));
        }
    }
}

static bool rule(const char *key, const char *value) {
    const Entry *e = find(S_RULES, key, (int)strlen(key));
    return e && !strcmp(e->value, value);
}

// one, few and many as in Slovak, or only one and many
static int pluralOf(long n) {
    if (n < 0) n = -n;
    return n == 1 ? 0 : (n >= 2 && n <= 4) || rule("numbers", "two") ? 1 : 2;
}

// "de le" is "du", "a el" is "al"
static void join(char *out, int size) {
    for (int i = 0; i < lists[S_JOINS].count; i++) {
        const Pattern *p = &lists[S_JOINS].items[i];
        const int n = (int)strlen(p->en), m = (int)strlen(p->out);
        for (char *at = out; (at = strstr(at, p->en)); at += m) {
            const unsigned char next = (unsigned char)at[n];
            if (isalnum(next) || next >= 0x80) { at += n - m; continue; }  // whole words only: not "de leur"
            const int rest = (int)strlen(at + n) + 1;
            if (at - out + m + rest > size) return;
            memmove(at + m, at + n, (size_t)rest);
            memcpy(at, p->out, (size_t)m);
        }
    }
}

// --- noun phrases -----------------------------------------------------------------------------

static bool startsWith(const char *s, int len, const char *with) {
    const int n = (int)strlen(with);
    return len >= n && !strncasecmp(s, with, (size_t)n);
}

static bool tryPatterns(int section, const char *s, int len, char *out, int size, int depth, int *usedLen);

// Notes behind the name of an item, for example " [2/3]<14>" or " (in hand)"; the text loses them.
static void takeTails(const char *s, int *len, char *tails, int size, int depth) {
    for (;;) {
        int from = -1;
        char piece[MAX_PHRASE] = "", all[MAX_PHRASE];
        const char last = *len ? s[*len - 1] : 0;
        const char open = last == ']' ? '[' : last == '>' ? '<' : last == ')' ? '(' : last == '"' ? '"' : 0;
        if (open) {
            for (from = *len - 2; from >= 0 && s[from] != open; from--) {}
            while (from > 0 && s[from - 1] == ' ') from--;
            if (from > 0) append(piece, sizeof piece, s + from, *len - from);
            if (from > 9 && !strncmp(s + from - 9, " entitled", 9)) from -= 9;
        }
        for (int i = from > 0 ? from : 0; i < *len; i += from > 0 ? *len : 1) {
            int used = 0;
            all[0] = 0;
            if (s[i] == ' ' && tryPatterns(S_TAILS, s + i, *len - i, all, sizeof all, depth + 1, &used)) {
                from = i;
                strcpy(piece, all);
                break;
            }
        }
        for (int i = 1; from <= 0 && i + 8 < *len; i++) {  // the name given by the player
            if (strncmp(s + i, " called ", 8)) continue;
            from = i;
            snprintf(piece, sizeof piece, " \"%.*s\"", *len - i - 8, s + i + 8);
        }
        if (from <= 0 || strlen(piece) + strlen(tails) + 1 > (size_t)size) return;
        char before[MAX_PHRASE];
        const Entry *quotes = find(S_TEXT, "\"\"", 2);  // the quotation marks of the language
        const int n = (int)strlen(piece);
        int left, right;
        const char *l = quotes ? part(quotes->value, '|', 0, &left) : NULL, *r = l ? part(quotes->value, '|', 1, &right) : NULL;
        if (r && n > 3 && piece[1] == '"' && piece[n - 1] == '"') {
            snprintf(before, sizeof before, " %.*s%.*s%.*s", left, l, n - 3, piece + 2, right, r);
            strcpy(piece, before);
        }
        snprintf(before, sizeof before, "%s", tails);
        tails[0] = 0;
        appendText(tails, size, piece);
        appendText(tails, size, before);
        *len = from;
    }
}

// Articles: the, a, your or none; adjectives may have a set of forms for each of the first, the next two and
// the last, divided by slashes, and a fourth one for a colour that stands alone.
enum { THE, A, YOUR, NONE, ARTICLES };
static const char *const articleKeys[ARTICLES] = {"the", "a", "your", "-"};
static int wantedArticle = -1;  // instead of the one in the text

static const char *adjForm(const char *forms, int article, int gender, int grammaticalCase, int *len) {
    int n;
    static char set[256];
    if (*forms == '<' || *forms == '>') forms++;  // its place
    if (strchr(forms, '/')) {
        const char *one = part(forms, '/', article == THE || (article == YOUR && gender >= PLURAL) ? 0 : article == NONE ? 2 : article == ARTICLES ? 3 : 1, &n);
        if (!one) return NULL;
        snprintf(set, sizeof set, "%.*s", n, one);
        forms = set;
    }
    const char *g = part(forms, '|', gender, &n);
    if (!g && gender == FEMININE_PLURAL) g = part(forms, '|', PLURAL, &n);
    if (!g) g = part(forms, '|', MASCULINE, &n);
    if (!g) g = part(forms, '|', 0, &n);  // one form for all, "de teck"
    if (!g) return NULL;
    static char copy[256];
    snprintf(copy, sizeof copy, "%.*s", n, g);
    const char *c = part(copy, ';', grammaticalCase, len);
    return c ? c : part(copy, ';', NOMINATIVE, len);
}

// gender ; nominative ; genitive ; accusative ; plural nominative ; plural genitive ; plural accusative
static const char *nounForm(const char *value, bool plural, int grammaticalCase, int *len) {
    const int base = plural ? 4 : 1;
    const char *f = part(value, ';', base + grammaticalCase, len);
    if (!f) f = part(value, ';', base, len);
    if (!f) f = part(value, ';', 1 + grammaticalCase, len);
    return f ? f : part(value, ';', 1, len);
}

static bool parseNoun(const char *s, int len, Phrase *p, int depth) {
    if (len <= 0 || len >= MAX_PHRASE || depth > 4) return false;
    char tails[MAX_PHRASE] = "", kind[MAX_PHRASE] = "", bonus[16] = "";
    takeTails(s, &len, tails, sizeof tails, depth);
    static const char *const articles[] = {"the ", "a ", "an ", "some ", "this ", "these ", "your ", NULL};
    long count = 0;
    bool yours = false;
    int article = NONE;
    for (int i = 0; articles[i]; i++) {
        if (!startsWith(s, len, articles[i])) continue;
        yours = !strcmp(articles[i], "your ") && !find(S_NOUNS, s, len);
        const int n = find(S_NOUNS, s, len) ? 0 : (int)strlen(articles[i]);
        if (n) article = i == 0 || i == 4 || i == 5 ? THE : i == 6 ? YOUR : A;
        s += n;
        len -= n;
        break;
    }
    if (wantedArticle >= 0) article = wantedArticle;
    if (len > 1 && isdigit((unsigned char)*s)) {
        char *end;
        count = strtol(s, &end, 10);
        if (*end != ' ' || end - s >= len) return false;
        len -= (int)(end + 1 - s);
        s = end + 1;
    }
    if (len > 3 && (*s == '+' || *s == '-') && isdigit((unsigned char)s[1])) {
        int n = 1;
        while (n < len && isdigit((unsigned char)s[n])) n++;
        if (n >= len || s[n] != ' ' || n > 8) return false;
        append(bonus, sizeof bonus, s, n + 1);
        s += n + 1;
        len -= n + 1;
    }

    const char *adjectives[4];
    int adjCount = 0;
    bool plural = false;
    const Entry *noun = NULL;
    for (;;) {
        noun = find(S_NOUNS, s, len);
        if (!noun && len > 2 && s[len - 1] == 's') {
            noun = find(S_NOUNS, s, len - 1);
            plural = noun != NULL;
        }
        if (noun) break;
        if (!kind[0]) {  // "scroll of teleportation", "sword of dragon slaying"
            bool cut = false;
            for (int i = 1; !cut && i + 4 < len; i++) {
                if (strncmp(s + i, " of ", 4)) continue;
                const char *k = s + i + 4;
                int kLen = len - i - 4;
                const Entry *e = find(S_KINDS, k, kLen);
                const char *space = e ? NULL : memchr(k, ' ', (size_t)kLen);
                char detail[128] = "";
                if (space) {  // the enemies of the rune
                    const Entry *whom = find(S_TEXT, k, (int)(space - k));
                    e = find(S_KINDS, space + 1, kLen - (int)(space + 1 - k));
                    if (!whom) e = NULL;
                    if (e) snprintf(detail, sizeof detail, " (%s)", whom->value);
                }
                if (!e) continue;
                snprintf(kind, sizeof kind, " %s%s", e->value, detail);
                len = i;
                cut = true;
            }
            if (cut) continue;
            const int c = len > 6 && !strncmp(s + len - 6, " charm", 6) ? 6 : len > 7 && !strncmp(s + len - 7, " charms", 7) ? 7 : 0;
            const Entry *e = c ? find(S_KINDS, s, len - c) : NULL;
            if (e) {
                snprintf(kind, sizeof kind, " %s", e->value);
                s += len - c + 1;
                len = c - 1;
                continue;
            }
        }
        const char *space = memchr(s, ' ', (size_t)len);
        const Entry *a = space && adjCount < 4 ? find(S_ADJ, s, (int)(space - s)) : NULL;
        if (!a) return false;
        adjectives[adjCount++] = a->value;
        len -= (int)(space + 1 - s);
        s = space + 1;
    }

    int gender = noun->value[0] == 'a' ? ANIMATE : noun->value[0] == 'm' ? MASCULINE : noun->value[0] == 'f' ? FEMININE : noun->value[0] == 'n' ? NEUTER : PLURAL;
    const Entry *your = yours && gender == ANIMATE && !find(S_ARTICLES, "your", 4) ? find(S_ADJ, "your", 4) : NULL;
    if (your && adjCount < 4) {
        memmove(adjectives + 1, adjectives, (size_t)adjCount * sizeof *adjectives);
        adjectives[0] = your->value;
        adjCount++;
    }
    if (count > 1) plural = true;
    const bool two = rule("numbers", "two"), after = rule("adjectives", "after");
    char key[8];
    const bool elided = noun->value[0] && noun->value[1] == '\'';  // l'arc, el arma
    const Entry *articleForms = NULL;
    snprintf(key, sizeof key, "%s'", articleKeys[article]);
    if (elided && !count) articleForms = find(S_ARTICLES, key, (int)strlen(key));
    if (!articleForms) articleForms = find(S_ARTICLES, key, (int)strlen(key) - 1);
    p->gender = plural ? PLURAL : gender;
    const int agreement = p->gender == PLURAL && (gender == FEMININE || noun->value[1] == 'f') ? FEMININE_PLURAL : p->gender;
    for (int c = 0; c < CASES; c++) {
        const int shape = count > 1 && !two && pluralOf(count) == 2 && c != GENITIVE ? GENITIVE : c;
        char *out = p->form[c];
        out[0] = 0;
        int n;
        const char *l = articleForms ? part(articleForms->value, '|', agreement, &n) : NULL;
        if (!l && articleForms) l = part(articleForms->value, '|', p->gender, &n);
        if (l) {
            char forms[128];
            snprintf(forms, sizeof forms, "%.*s", n, l);
            const char *f = part(forms, ';', c, &n);
            if (!f) f = part(forms, ';', NOMINATIVE, &n);
            if (f) append(out, MAX_PHRASE, f, n);
        }
        if (count > 0) snprintf(out + strlen(out), (size_t)(MAX_PHRASE - (int)strlen(out)), "%ld ", count);
        appendText(out, MAX_PHRASE, bonus);
        char behind[MAX_PHRASE] = "";
        for (int i = 0; i < adjCount; i++) {
            const char *a = adjForm(adjectives[i], article, agreement, shape, &n);
            if (!a) continue;
            const bool last = *adjectives[i] == '>' || (after && *adjectives[i] != '<');
            if (last) appendText(behind, sizeof behind, " ");
            append(last ? behind : out, MAX_PHRASE, a, n);
            if (!last) appendText(out, MAX_PHRASE, " ");
        }
        const char *f = nounForm(noun->value, plural, shape, &n);
        if (!f) return false;
        append(out, MAX_PHRASE, f, n);
        appendText(out, MAX_PHRASE, behind);
        appendText(out, MAX_PHRASE, kind);
        appendText(out, MAX_PHRASE, tails);
    }
    return true;
}

// --- patterns ---------------------------------------------------------------------------------

// "flies, moves quickly and is invisible": every part is a phrase of its own.
static bool translateList(const char *s, int len, char *out, int size, int depth) {
    int from = 0, n = 0;
    out[0] = 0;
    for (int i = 0; i <= len; i++) {
        const int by = i == len ? 1 : !strncmp(s + i, ", and ", 6) && i + 6 < len ? 6 : !strncmp(s + i, " and ", 5) && i + 5 < len ? 5 : !strncmp(s + i, ", ", 2) ? 2 : 0;
        if (!by) continue;
        char one[MAX_PHRASE] = "";
        const Entry *e = find(S_PHRASES, s + from, i - from);
        if (e) appendText(one, sizeof one, e->value);
        else if (!tryPatterns(S_PHRASES, s + from, i - from, one, sizeof one, depth + 1, NULL)) {
            if (by == 5) continue;  // "and" inside of a phrase
            return false;
        }
        if (n++) appendText(out, size, ", ");
        appendText(out, size, one);
        i += by - 1;
        from = i + 1;
    }
    return n > 0;
}

// A free text stays within one sentence, so that a pattern never swallows the sentences between two others.
static bool oneSentence(const char *s, int len) {
    for (int i = 0; i + 2 < len; i++) {
        if (s[i] == '\n') return false;
        if (strchr(".!?", s[i]) && s[i + 1] == ' ' && (isupper((unsigned char)s[i + 2]) || s[i + 2] == ' ' || s[i + 2] == '(')) return false;
    }
    return true;
}

// Many patterns ask about the same piece of the same text, so the answers for the text being translated are kept.
typedef struct { unsigned text; int from, len; char kind, depth; bool fits; } Answer;
static Answer answers[ANSWERS];
static char plain[MAX_TEXT];  // the text being translated, without its colours
static unsigned plainNumber;

static bool fitsAnew(const Capture *c, int depth) {
    const char *s = c->at;
    const int len = c->len;
    if (!len) return c->kind == 'r';
    switch (c->kind) {
        case 'd': {
            int i = *s == '+' || *s == '-', digits = 0;
            for (; i < len; i++) {
                if (isdigit((unsigned char)s[i])) digits++;
                else if ((s[i] != '.' && s[i] != '-') || i + 1 == len || !digits) return false;  // also 1.5 and 2-4
            }
            return digits > 0;
        }
        case 'n': { Phrase p; return parseNoun(s, len, &p, depth); }
        case 'v': return find(S_VERBS, s, len) != NULL;
        case 'w': return find(S_WORDS, s, len) != NULL;
        case 'j': return find(S_ADJ, s, len) != NULL;
        case 'k': return find(S_KINDS, s, len) != NULL;
        case 'p': case 'l': { char out[1024]; return translateList(s, len, out, sizeof out, depth); }
        default: return oneSentence(s, len);
    }
}

static bool fits(const Capture *c, int depth) {
    if ((c->kind != 'n' && c->kind != 'p' && c->kind != 'l') || c->at < plain || c->at >= plain + sizeof plain) return fitsAnew(c, depth);
    const int from = (int)(c->at - plain);
    Answer *a = &answers[((unsigned)from * 31u + (unsigned)c->len * 1009u + (unsigned)depth * 7u + (c->kind == 'n')) % ANSWERS];
    if (a->text == plainNumber && a->from == from && a->len == c->len && a->kind == c->kind && a->depth == depth) return a->fits;
    const bool answer = fitsAnew(c, depth);
    *a = (Answer){plainNumber, from, c->len, c->kind, (char)depth, answer};
    return answer;
}

typedef struct { const char *s, *end; Capture captures[MAX_CAPTURES]; const char *pattern; int depth; } Match;

static int captureIndex(const char *pattern, const char *at) {
    int n = 0;
    for (; pattern < at; pattern++) n += *pattern == '{';
    return n;
}

// `after` is where the pattern continues behind the alternative being matched.
static bool match(Match *m, const char *p, const char *s, const char *after) {
    for (;;) {
        if (after && (*p == '|' || *p == '>')) { p = after; after = NULL; }
        if (!*p) return s == m->end;
        if (*p == '<') {
            const char *close = strchr(p, '>');
            if (!close) return false;
            for (const char *a = p + 1; a <= close; a++) {
                if (match(m, a, s, close + 1)) return true;
                while (a < close && *a != '|') a++;
            }
            return false;
        }
        if (*p == '{') {
            const int i = captureIndex(m->pattern, p);
            if (i >= MAX_CAPTURES) return false;
            const char next = p[3];
            const bool literal = next && next != '<' && next != '{' && !(after && (next == '|' || next == '>'));
            for (const char *e = s; e <= m->end; e++) {
                if (literal && (e == m->end || *e != next)) continue;
                Capture c = {s, (int)(e - s), p[1]};
                if (p[1] == 'd' && e > s && !strchr("+-.0123456789", e[-1])) return false;
                if (!fits(&c, m->depth + 1)) continue;
                if (!match(m, p + 3, e, after)) continue;
                m->captures[i] = c;
                return true;
            }
            return false;
        }
        if (s >= m->end) return false;
        if (*p != *s && !((s == m->s || after) && tolower((unsigned char)*p) == tolower((unsigned char)*s))) return false;
        p++;
        s++;
    }
}

// {1} the text, {1a} accusative, {1g} genitive, {1f} feminine; {1:m|f|n|p} by gender, {1#one|few|many} by number;
// {1t} {1i} {1y} {1b} with "the", "a", "your" or no article, also together with a case: {1ya}
static void compose(const char *t, const Match *m, char *out, int size) {
    while (*t) {
        const char *close = *t == '{' ? strchr(t, '}') : NULL;
        if (!close) {
            const int n = (int)strcspn(t + 1, "{") + 1;
            append(out, size, t, n);
            t += n;
            continue;
        }
        const Capture *c = &m->captures[t[1] >= '1' && t[1] <= '9' ? t[1] - '1' : 0];
        const char how = t[2];
        int grammaticalCase = NOMINATIVE, article = -1;
        for (const char *h = t + 2; how != ':' && how != '#' && h < close; h++) {
            if (*h == 'a') grammaticalCase = ACCUSATIVE;
            else if (*h == 'g') grammaticalCase = GENITIVE;
            else if (*h == 't') article = THE;
            else if (*h == 'i') article = A;
            else if (*h == 'y') article = YOUR;
            else if (*h == 'b') article = NONE;
        }
        const char *s = c->at ? c->at : "";
        const int len = c->at ? c->len : 0;
        char text[1024] = "";
        int n;
        if (how == ':' || how == '#') {
            char choices[256];
            snprintf(choices, sizeof choices, "%.*s", (int)(close - t - 3), t + 3);
            int which = 0;
            Phrase p;
            if (how == '#') which = pluralOf(strtol(s, NULL, 10));
            else if (len && parseNoun(s, len, &p, m->depth)) which = p.gender == ANIMATE ? 0 : p.gender - 1;
            const char *choice = part(choices, '|', which, &n);
            if (choice) append(text, sizeof text, choice, n);
        } else if (c->kind == 'n' && len) {
            Phrase p;
            wantedArticle = article;
            if (parseNoun(s, len, &p, m->depth)) appendText(text, sizeof text, p.form[grammaticalCase]);
            wantedArticle = -1;
        } else if (c->kind == 'j') {
            const char *forms = find(S_ADJ, s, len)->value;
            const char *a = adjForm(forms, how == 'b' ? ARTICLES : A, how == 'f' ? FEMININE : MASCULINE, NOMINATIVE, &n);
            if (a && *forms == '>' && how == 'b') {  // "aus Teak", "d'or": only the wood or the metal
                const char *space = memchr(a, '\'', (size_t)n);
                if (!space) space = memchr(a, ' ', (size_t)n);
                if (space) { n -= (int)(space + 1 - a); a = space + 1; }
            }
            if (a) append(text, sizeof text, a, n);
        } else if (c->kind == 'v' || c->kind == 'w' || c->kind == 'k') {
            appendText(text, sizeof text, find(c->kind == 'v' ? S_VERBS : c->kind == 'w' ? S_WORDS : S_KINDS, s, len)->value);
        } else if (c->kind == 'p' || c->kind == 'l') {
            translateList(s, len, text, sizeof text, m->depth);
        } else if ((c->kind != 'r' && c->kind != 't') || !translatePhrase(s, len, text, sizeof text, m->depth + 1)) {
            append(text, sizeof text, s, len);
        }
        appendText(out, size, text);
        t = close + 1;
    }
    join(out, size);
}

static bool contains(const char *s, int len, const char *needle, int n) {
    for (const char *p = s, *last = s + len - n; p <= last; p++) {
        p = memchr(p, *needle, (size_t)(last - p + 1));
        if (!p) return false;
        if (!memcmp(p, needle, (size_t)n)) return true;
    }
    return false;
}

static bool tryPatterns(int section, const char *s, int len, char *out, int size, int depth, int *usedLen) {
    if (depth > 4) return false;
    for (int i = 0; i < lists[section].count; i++) {
        const Pattern *p = &lists[section].items[i];
        if (len > 1 && *p->en != '{' && *p->en != '<') {  // most of them begin otherwise
            if (tolower((unsigned char)*p->en) != tolower((unsigned char)*s)) continue;
            if (p->en[1] && p->en[1] != '{' && p->en[1] != '<' && p->en[1] != s[1]) continue;
        }
        if (p->needleLen > len || (p->needleLen && !contains(s, len, p->needle, p->needleLen))) continue;
        Match m = {.s = s, .end = s + len, .pattern = p->en, .depth = depth};
        if (!match(&m, p->en, s, NULL)) continue;
        if (usedLen) *usedLen = len;
        compose(p->out, &m, out, size);
        return true;
    }
    return false;
}

// --- texts ------------------------------------------------------------------------------------

static bool translateExact(const char *s, int len, char *out, int size) {
    const Entry *e = find(S_TEXT, s, len);
    if (!e) return false;
    out[0] = 0;
    appendText(out, size, e->value);
    if (isupper((unsigned char)*s)) langCapital(out);
    return true;
}

static bool translateWhole(const char *s, int len, char *out, int size, int depth) {
    if (translateExact(s, len, out, size)) return true;
    out[0] = 0;
    if (tryPatterns(S_PATTERNS, s, len, out, size, depth, NULL)) return true;
    Phrase p;
    if (!parseNoun(s, len, &p, depth)) return false;
    snprintf(out, (size_t)size, "%s", p.form[NOMINATIVE]);
    return true;
}

// One sentence or a piece of it. The result begins with a capital letter where the original does.
static bool translatePhrase(const char *s, int len, char *out, int size, int depth) {
    if (len <= 0 || depth > 4) return false;
    bool ok = translateWhole(s, len, out, size, depth);
    const char last = s[len - 1];
    if (!ok && len > 1 && strchr(".!?:,", last)) {
        ok = translateWhole(s, len - 1, out, size, depth);
        if (ok) append(out, size, &last, 1);
    } else if (!ok) {
        char dotted[1024];
        if (len + 2 < (int)sizeof dotted) {
            snprintf(dotted, sizeof dotted, "%.*s.", len, s);
            ok = translateWhole(dotted, len + 1, out, size, depth);
            const int n = (int)strlen(out);
            if (ok && n && out[n - 1] == '.') out[n - 1] = 0;
        }
    }
    if (!ok) {  // "…, but does no damage"
        const char mark = strchr(".!", last) ? last : 0;
        const int end = len - (mark != 0);
        for (int i = end - 4; !ok && i > 3; i--) {
            if (s[i] != ' ' && s[i] != ',') continue;
            char tail[MAX_PHRASE] = "";
            if (!tryPatterns(S_CLAUSES, s + i, end - i, tail, sizeof tail, depth + 1, NULL)) continue;
            ok = translatePhrase(s, i, out, size, depth + 1);
            if (ok) {
                appendText(out, size, tail);
                if (mark) append(out, size, &mark, 1);
            }
        }
    }
    if (ok && isupper((unsigned char)*s)) langCapital(out);
    return ok;
}

static bool hasLetters(const char *s, int len) {
    int n = 0;
    for (int i = 0; i < len; i++) {
        if ((unsigned char)s[i] >= 0x80) return false;  // translated already
        n += isalpha((unsigned char)s[i]) != 0;
    }
    return n > 1;
}

// Plain text cut at the ends of sentences and lines. A segment holds the spaces behind it separately.
typedef struct { int from, to; } Segment;

static int cut(const char *s, int from, int len, Segment *out) {
    int n = 0;
    for (int i = from; i < len && n < MAX_SEGMENTS;) {
        int e = i;
        for (; e < len && s[e] != '\n'; e++) {
            if (!strchr(".!?;)\"", s[e]) || e + 1 >= len || s[e + 1] != ' ') continue;
            if (s[e] == ';' || s[e] == '.' || s[e] == '!' || s[e] == '?') { e++; break; }
            if (e > i && strchr(".!?", s[e - 1])) { e++; break; }
        }
        const int next = e;
        while (e > i && s[e - 1] == ' ') e--;
        if (e > i) out[n++] = (Segment){i, e};
        e = next;
        while (e < len && (s[e] == ' ' || s[e] == '\n')) e++;
        i = e;
    }
    return n;
}

typedef struct { int at; char bytes[ESCAPE_BYTES]; } Color;

static bool translate(const char *text, char *out, int size) {
    static char piece[MAX_TEXT];
    static Color colors[MAX_COLORS];
    int len = 0, colorCount = 0;
    for (const char *s = text; *s;) {
        if (*s == ESCAPE && s[1] && s[2] && s[3]) {
            if (colorCount < MAX_COLORS) {
                colors[colorCount].at = len;
                memcpy(colors[colorCount++].bytes, s, ESCAPE_BYTES);
            }
            s += ESCAPE_BYTES;
        } else {
            if (len >= MAX_TEXT - 1) return false;
            plain[len++] = *s++;
        }
    }
    plain[len] = 0;
    plainNumber++;

    // what stands before the text: spaces, bullets, the letter of an item
    int start = 0;
    while (start < len && strchr(" *~}\n", plain[start])) start++;
    if (start + 2 < len && isalnum((unsigned char)plain[start]) && strchr(")}", plain[start + 1])) start += 2;  // } for a protected one
    while (start < len && strchr(" *~}\n", plain[start])) start++;
    if (!hasLetters(plain + start, len - start)) return false;

    static Segment segments[MAX_SEGMENTS];
    const int n = cut(plain, start, len, segments);
    if (n == MAX_SEGMENTS) return false;
    out[0] = 0;
    int color = 0, done = 0;
    bool any = false;
    for (int i = 0; i < n;) {
        // the colours met so far; those inside of a sentence that is reordered wait for the next one
        const char *active = NULL;
        while (done < segments[i].from || (color < colorCount && colors[color].at <= segments[i].from)) {
            if (color < colorCount && colors[color].at <= done) {
                active = colors[color++].bytes;
                append(out, size, active, ESCAPE_BYTES);
            } else {
                append(out, size, plain + done++, 1);
            }
        }
        int run = n - i < RUN_EXACT ? n - i : RUN_EXACT;
        bool ok = false;
        for (; run > 0; run--) {
            const char *s = plain + segments[i].from;
            const int l = segments[i + run - 1].to - segments[i].from;
            ok = run > RUN_PATTERN ? translateExact(s, l, piece, sizeof piece) : translatePhrase(s, l, piece, sizeof piece, 0);
            if (ok) break;
        }
        if (ok) {
            appendText(out, size, piece);
            any = true;
            done = segments[i + run - 1].to;
            while (color < colorCount && colors[color].at < done) append(out, size, colors[color++].bytes, ESCAPE_BYTES);
        } else {
            run = 1;
            if (reportMissing && hasLetters(plain + segments[i].from, segments[i].to - segments[i].from)) {
                snprintf(piece, sizeof piece, "%.*s", segments[i].to - segments[i].from, plain + segments[i].from);
                reportMissing(piece);
            }
            for (; done < segments[i].to; done++) {
                while (color < colorCount && colors[color].at <= done) append(out, size, colors[color++].bytes, ESCAPE_BYTES);
                append(out, size, plain + done, 1);
            }
        }
        i += run;
    }
    append(out, size, plain + done, len - done);
    while (color < colorCount) append(out, size, colors[color++].bytes, ESCAPE_BYTES);
    return any;
}

const char *tr(const char *english) {
    if (!data || !english || !*english) return english;
    const unsigned slot = hashOf(0, english, (int)strlen(english)) % CACHE;
    if (cache[slot].key && !strcmp(cache[slot].key, english)) return cache[slot].value ? cache[slot].value : english;
    static char out[MAX_TEXT];
    const bool ok = translate(english, out, sizeof out);
    free(cache[slot].key);
    free(graves[grave]);  // the caller may still hold it for a moment
    graves[grave] = cache[slot].value;
    grave = (grave + 1) % GRAVES;
    cache[slot].key = strdup(english);
    cache[slot].value = ok ? strdup(out) : NULL;
    return cache[slot].value ? cache[slot].value : english;
}
