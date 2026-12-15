/* Frontend-owned immutable help. Never use a suggestion for name resolution. */
#define APX_DOC(n, u, s, d, e, a, links) {n, u, s, d, e, a, d links},
static const ApxDoc help_table[] = {
#include "apx_reference.inc"
};
#undef APX_DOC
#define DOC_COUNT (sizeof help_table / sizeof *help_table)

static char ascii_lower(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 'a' - 'A') : c; }
static int word_char(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
}
static size_t fold_name(const char *s, char out[65]) {
    size_t n = 0;
    for (; *s; ++s) {
        if (*s == '_' || *s == '-' || *s == ' ')
            continue;
        if (n == 64 || !word_char(*s)) {
            out[0] = 0;
            return 0;
        }
        out[n++] = ascii_lower(*s);
    }
    out[n] = 0;
    return n;
}
static int one_edit(const char *a, size_t n, const char *b, size_t m) {
    if (n > m)
        return one_edit(b, m, a, n);
    if (m > n + 1)
        return 0;
    size_t i = 0;
    while (i < n && a[i] == b[i])
        ++i;
    if (n != m)
        return !strcmp(a + i, b + i + 1);
    if (i == n || !strcmp(a + i + 1, b + i + 1))
        return 1;
    return i + 1 < n && a[i] == b[i + 1] && a[i + 1] == b[i] && !strcmp(a + i + 2, b + i + 2);
}
static const ApxDoc *suggest_builtin(const char *name, int exact) {
    char query[65], key[65];
    size_t n = fold_name(name, query);
    const ApxDoc *best = NULL, *string_op = NULL;
    int tied = 0;
    size_t suffixes = 0;
    for (size_t i = 0; i < DOC_COUNT; i++) {
        const ApxDoc *d = &help_table[i];
        if (!strcmp(name, d->name))
            return d;
        if (exact || n < 3)
            continue;
        size_t m = fold_name(d->name, key);
        if (!strcmp(key, query))
            return d;
        /* A missing str_ is useful advice only for a unique family suffix.
         * Never resolve a call or guess between e.g. str_find and bytes_find. */
        const char *sep = strchr(d->name, '_');
        if (n >= 4 && sep && !strcmp(sep + 1, name)) {
            suffixes++;
            if (!strncmp(d->name, "str_", 4))
                string_op = d;
        }
        if (n >= 5 && m >= 5 && one_edit(query, n, key, m)) {
            if (best)
                tied = 1;
            best = d;
        }
    }
    if (string_op && suffixes == 1 && !best)
        return string_op;
    return tied ? NULL : best;
}
static const char *call_hint(ApxContext *ctx, const char *name, int arity) {
    const ApxDoc *d = suggest_builtin(name, arity);
    const char *base =
        arity ? "wrong number of call arguments" : "unknown symbol, type, field or callable";
    if (!d)
        return base;
    ApxBuffer b;
    apx_buf_init(&b, ctx);
    apx_buf_printf(&b, "%s. %s%s. %s", base, arity ? "Signature: " : "Suggested: ", d->signature,
                   d->detail);
    if (*d->example)
        apx_buf_printf(&b, " Example: %s", d->example);
    return b.data;
}

/* Exact matches first, then intent terms, names, family and description.
 * Fixed input, corpus and top-k bounds. Equal scores stay in registry order. */
static const char *after_word(const char *s, const char *word, size_t n) {
    while (*s) {
        if (!word_char(*s)) {
            ++s;
            continue;
        }
        size_t i = 0;
        while (word_char(s[i]))
            i++;
        if (i == n) {
            size_t j = 0;
            while (j < n && ascii_lower(s[j]) == ascii_lower(word[j]))
                ++j;
            if (j == n)
                return s + i;
        }
        s += i;
    }
    return NULL;
}
size_t apx_find_docs(const char *q, int exact, size_t limit, const ApxDoc **out) {
    if (!q || !out || !limit || limit > 8 || strlen(q) > 256)
        return 0;
    const char *canonical = compact_builtin(q);
    const ApxDoc *preferred = suggest_builtin(canonical ? canonical : q, exact);
    if (exact) {
        if (preferred)
            out[0] = preferred;
        return preferred ? 1 : 0;
    }
    /* Keep only distinct meaningful words. Two bytes plus one separator per
     * word, except for the final separator: 86 slots cover 256 bytes. */
    struct Term { const char *start; size_t length; } terms[86];
    size_t count = 0;
    for (const char *s = q; *s;) {
        if (!word_char(*s)) {
            ++s;
            continue;
        }
        const char *start = s;
        while (word_char(*s))
            ++s;
        size_t n = (size_t)(s - start);
        if (n < 2 || after_word("by for to of the in with an from on and as into", start, n))
            continue;
        size_t k = 0;
        for (; k < count; k++) {
            if (terms[k].length != n)
                continue;
            size_t j = 0;
            while (j < n && ascii_lower(terms[k].start[j]) == ascii_lower(start[j]))
                ++j;
            if (j == n)
                break;
        }
        if (k == count)
            terms[count++] = (struct Term){start, n};
    }
    int scores[8] = {0};
    size_t used = 0;
    for (size_t i = 0; i < DOC_COUNT; i++) {
        const ApxDoc *d = &help_table[i];
        int score = d == preferred ? 100000 : 0;
        /* Count each term once, using its strongest evidence. Matching both
         * the action and its operand beats repeating one in several fields. */
        const char *suffix = d->name;
        for (size_t j = 0; j < count; j++) {
            const char *s = terms[j].start;
            size_t n = terms[j].length;
            const char *next = after_word(suffix, s, n);
            if (next) {
                /* Break directional ties (text_to_bytes vs bytes_to_text)
                 * without outweighing a stronger action or operand match. */
                score += suffix == d->name ? 12 : 13;
                suffix = next;
            } else if (after_word(d->name, s, n))
                score += 12;
            else if (after_word(d->aliases, s, n))
                score += 10;
            else if (after_word(strrchr(d->uri, '/') + 1, s, n))
                score += 3;
            else if (after_word(d->detail, s, n))
                score += 2;
        }
        if (score <= 0)
            continue;
        size_t pos = 0;
        while (pos < used && scores[pos] >= score)
            pos++;
        if (pos >= limit)
            continue;
        if (used < limit)
            used++;
        for (size_t j = used - 1; j > pos; j--) {
            out[j] = out[j - 1];
            scores[j] = scores[j - 1];
        }
        out[pos] = d;
        scores[pos] = score;
    }
    return used;
}
#undef DOC_COUNT
