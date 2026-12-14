/* Lifecycle semantics for the opt-in authoring library. The JSON arena lives
 * for one request; no pointers into it survive in the process-local cache. */
#define _GNU_SOURCE
#include "apx_library.h"
#include "apx_hash.h"
#include "apx_frontend.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef ApxValue V;
#define field apx_json_get
#define count apx_json_length
#define item apx_json_item
static const char *string(V *v) {
    const char *s = apx_json_string(v);
    return s && strlen(s) == count(v) ? s : NULL;
}
static const char *str(V *v, const char *key) { return string(field(v, key)); }
static int integer(V *v, const char *key) { return (int)apx_json_integer(field(v, key)); }
static int is_key(const char *s) {
    return s && *s && strlen(s) <= 64 &&
           strspn(s, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-") == strlen(s);
}
static int is_hash(const char *s, const char *prefix) {
    size_t n = strlen(prefix);
    return s && !strncmp(s, prefix, n) && strlen(s + n) == 64 && strspn(s + n, "0123456789abcdef") == 64;
}
static const char corrupt[] = "corrupt_library", limit_error[] = "resource_limit";
char *apx_library_error(const char *kind) {
    char *p = NULL;
    if (asprintf(&p, "{\"schema\":\"apodexis.library_error.v1\",\"status\":\"error\",\"error\":\"%s\"}",
                 kind) < 0)
        return NULL;
    return p;
}
/* Bounded JSON construction. Never feed stored strings to a format string or
 * a shell. The 1.25 MiB limit leaves room for an escaped second copy. */
typedef struct {
    char *s;
    size_t n, cap;
    int failed;
} Buf;
static void append(Buf *b, const char *s, size_t n) {
    if (b->failed)
        return;
    if (!s || n > APX_LIB_REPLY - b->n) {
        b->failed = 1;
        return;
    }
    if (b->n + n + 1 > b->cap) {
        size_t cap = b->cap ? b->cap : 256;
        while (cap < b->n + n + 1)
            cap *= 2;
        char *p = realloc(b->s, cap);
        if (!p) {
            b->failed = 1;
            return;
        }
        b->s = p;
        b->cap = cap;
    }
    memcpy(b->s + b->n, s, n);
    b->n += n;
    b->s[b->n] = 0;
}
static void put(Buf *b, const char *s) { append(b, s, s ? strlen(s) : 0); }
static void number(Buf *b, size_t n) {
    char s[32];
    snprintf(s, sizeof s, "%zu", n);
    put(b, s);
}
static void quote(Buf *b, const char *s) {
    if (!s) {
        b->failed = 1;
        return;
    }
    put(b, "\"");
    const char *start = s;
    for (; *s && !b->failed; s++) {
        unsigned char c = (unsigned char)*s;
        if (c >= 32 && c != '"' && c != '\\')
            continue;
        append(b, start, (size_t)(s - start));
        start = s + 1;
        if (c == '\n')
            put(b, "\\n");
        else if (c == '\t')
            put(b, "\\t");
        else if (c == '\r')
            put(b, "\\r");
        else if (c == '"')
            put(b, "\\\"");
        else if (c == '\\')
            put(b, "\\\\");
        else {
            char hex[7];
            snprintf(hex, sizeof hex, "\\u%04x", c);
            put(b, hex);
        }
    }
    append(b, start, (size_t)(s - start));
    put(b, "\"");
}
static void json(Buf *b, V *v) {
    if (!v) {
        b->failed = 1;
        return;
    }
    char *s = apx_json_encode(v);
    put(b, s);
    free(s);
}
static void begin(Buf *b, const char *op, int ok) {
    put(b, "{\"schema\":\"apodexis.library_");
    put(b, op);
    put(b, ".v1\",\"status\":");
    quote(b, ok ? "ok" : "error");
}
static char *finish(Buf *b, const char *error) {
    if (!error && !b->failed && b->s)
        return b->s;
    free(b->s);
    return apx_library_error(error ? error : limit_error);
}
static char *receipt(const char *op, V *tool) {
    Buf b = {0};
    begin(&b, op, 1);
    put(&b, ",\"tool\":");
    json(&b, tool);
    put(&b, "}");
    if (b.failed) {
        free(b.s);
        return NULL;
    }
    return b.s;
}

/* Validate persisted control fields before indexing. The catalog checksum is
 * an integrity check, not an authentication boundary against its owner. */
typedef struct {
    V *row, *tool;
    const char *name, *id;
    int version, current;
} Entry;
typedef struct {
    ApxLibrary catalog;
    Entry entries[APX_LIB_ROWS];
    size_t n;
} View;
static Entry *find(View *v, const char *name, int version) {
    for (size_t i = v->n; i; i--) {
        Entry *e = &v->entries[i - 1];
        if ((!version || e->version == version) && !strcmp(name, e->name))
            return e;
    }
    return NULL;
}
static int index_rows(View *v) {
    v->n = 0;
    for (size_t i = 0; i < count(v->catalog.rows); i++) {
        V *row = item(v->catalog.rows, i), *t = field(row, "tool");
        const char *name = str(t, "name"), *id = str(row, "mutation_id");
        if (!is_key(name) || !is_key(id) || !is_hash(str(row, "request_hash"), "") ||
            !is_hash(str(t, "source_text_hash"), "apxs1:") || !is_hash(str(t, "source_hash"), "apx1:") ||
            !is_hash(str(t, "contract_hash"), "apxc1:") || !str(t, "language_version") ||
            !str(t, "description") || !str(t, "input_type") || !str(t, "output_type") ||
            !str(row, "pseudocode") || apx_json_kind(field(row, "contract")) != 6 ||
            integer(t, "test_count") < 1)
            return 0;
        Entry *head = find(v, name, 0);
        int prev = head ? head->version : 0;
        if (apx_json_integer(field(t, "version")) != prev + 1 ||
            apx_json_integer(field(t, "previous_version")) != prev || integer(t, "restored_from") < 0 ||
            integer(t, "restored_from") >= prev + (prev == 0))
            return 0;
        for (size_t j = 0; j < i; j++)
            if (!strcmp(id, v->entries[j].id))
                return 0;
        if (head)
            head->current = 0;
        v->entries[v->n++] = (Entry){row, t, name, id, prev + 1, 1};
    }
    return 1;
}
static const char *load(int fd, View *v, int exclusive) {
    const char *error = apx_library_load(fd, &v->catalog, exclusive);
    if (!error && !index_rows(v)) {
        apx_library_end(fd, &v->catalog);
        return corrupt;
    }
    return error;
}
static char *read_source(int fd, Entry *e) {
    return apx_library_source(fd, str(e->tool, "source_text_hash") + 6);
}
static int cmp_name(const void *a, const void *b) {
    return strcmp((*(Entry *const *)a)->name, (*(Entry *const *)b)->name);
}
static int has(const char *text, const char *query) { return !query || strcasestr(text, query) != NULL; }
static int matches(Entry *e, V *args) {
    const char *q = str(args, "query"), *in = str(args, "input_type"), *out = str(args, "output_type");
    const char *a = str(e->tool, "input_type"), *b = str(e->tool, "output_type");
    return (!in || !strcmp(a, in)) && (!out || !strcmp(b, out)) &&
           (has(e->name, q) || has(str(e->tool, "description"), q) || has(a, q) || has(b, q));
}
/* Length-independent framing for query and mutation fingerprints. Strings are
 * JSON-quoted; field order on the wire and the RPC id never enter identity. */
static void fingerprint(const char *op, V *args, const char *revision, char digest[65]) {
    static const char *keys[] = {"name",           "description", "source", "expected_version",
                                 "target_version", "version",     "query",  "input_type",
                                 "output_type",    "limit"};
    Buf b = {0};
    put(&b, op);
    put(&b, ":");
    put(&b, revision);
    for (size_t i = 0; i < sizeof keys / sizeof keys[0]; i++) {
        V *val = field(args, keys[i]);
        put(&b, "|");
        if (!val)
            continue;
        if (string(val))
            quote(&b, string(val));
        else
            number(&b, (size_t)apx_json_integer(val));
    }
    if (b.failed)
        digest[0] = 0;
    else
        apx_sha256(b.s, b.n, digest);
    free(b.s);
}
static const char *page(Buf *b, View *v, V *args, Entry *selected) {
    Entry *list[APX_LIB_ROWS];
    size_t n = 0;
    for (size_t i = v->n; i; i--) {
        Entry *e = &v->entries[i - 1];
        if (selected ? !strcmp(e->name, selected->name) : e->current && matches(e, args))
            list[n++] = e;
    }
    if (!selected)
        qsort(list, n, sizeof *list, cmp_name);
    size_t offset = 0, limit = field(args, "limit") ? (size_t)integer(args, "limit") : APX_LIB_PAGE;
    char digest[65];
    fingerprint(selected ? "history" : "search", args, v->catalog.revision, digest);
    if (!digest[0])
        return limit_error;
    const char *cursor = str(args, "cursor");
    if (cursor) {
        if (strncmp(cursor, digest, 64) || cursor[64] != ':' || cursor[65] < '1' || cursor[65] > '9' ||
            strspn(cursor + 65, "0123456789") != strlen(cursor + 65))
            return "stale_cursor";
        offset = strtoul(cursor + 65, NULL, 10);
        if (offset >= n || offset % limit)
            return "stale_cursor";
    }
    put(b, selected ? ",\"history\":[" : ",\"tools\":[");
    size_t end = offset + limit;
    if (end > n)
        end = n;
    for (size_t i = offset; i < end; i++) {
        if (i != offset)
            put(b, ",");
        json(b, list[i]->tool);
    }
    put(b, "],\"next_cursor\":");
    if (end < n) {
        put(b, "\"");
        put(b, digest);
        put(b, ":");
        number(b, end);
        put(b, "\"");
    } else
        put(b, "null");
    return NULL;
}
static char *inspect(int fd, View *v, V *args) {
    Entry *e = find(v, str(args, "name"), integer(args, "version"));
    if (!e)
        return apx_library_error("not_found");
    char *src = read_source(fd, e);
    if (!src)
        return apx_library_error(corrupt);
    Buf b = {0};
    begin(&b, "inspect", 1);
    put(&b, ",\"tool\":");
    json(&b, e->tool);
    put(&b, ",\"source\":");
    quote(&b, src);
    free(src);
    put(&b, ",\"pseudocode\":");
    json(&b, field(e->row, "pseudocode"));
    put(&b, ",\"contract\":");
    json(&b, field(e->row, "contract"));
    put(&b, ",\"permissions\":\"denied\"");
    const char *error = page(&b, v, args, e);
    put(&b, "}");
    return finish(&b, error);
}
/* One exact replacement hunk. Trim only whole common lines, never a partial
 * UTF-8 character. Two linear scans, including on completely different files. */
static void hunk(Buf *b, char *a, char *d) {
    size_t start = 0, line = 1, x = strlen(a), y = strlen(d);
    for (size_t i = 0; i < x && i < y && a[i] == d[i]; i++)
        if (a[i] == '\n') {
            start = i + 1;
            line++;
        }
    if (x == y && !strcmp(a, d))
        start = x;
    size_t suffix = 0;
    for (size_t i = 1; i <= x - start && i <= y - start && a[x - i] == d[y - i]; i++) {
        if ((i == x || a[x - i - 1] == '\n') && (i == y || d[y - i - 1] == '\n'))
            suffix = i;
    }
    a[x - suffix] = 0;
    d[y - suffix] = 0;
    put(b, ",\"start_line\":");
    number(b, line);
    put(b, ",\"removed\":");
    quote(b, a + start);
    put(b, ",\"added\":");
    quote(b, d + start);
}
static char *diff(int fd, View *v, V *args) {
    Entry *a = find(v, str(args, "name"), integer(args, "from_version")),
          *d = find(v, str(args, "name"), integer(args, "to_version"));
    if (!a || !d)
        return apx_library_error("not_found");
    char *left = read_source(fd, a), *right = read_source(fd, d);
    Buf b = {0};
    if (left && right) {
        begin(&b, "diff", 1);
        put(&b, ",\"before\":");
        json(&b, a->tool);
        put(&b, ",\"after\":");
        json(&b, d->tool);
        put(&b, ",\"before_contract\":");
        json(&b, field(a->row, "contract"));
        put(&b, ",\"after_contract\":");
        json(&b, field(d->row, "contract"));
        put(&b, ",\"contract_changed\":");
        put(&b, strcmp(str(a->tool, "contract_hash"), str(d->tool, "contract_hash")) ? "true" : "false");
        hunk(&b, left, right);
        put(&b, "}");
    }
    free(left);
    free(right);
    return finish(&b, b.s ? NULL : corrupt);
}
static char *invoke(int fd, View *v, V *args, const ApxLibraryDriver *driver) {
    Entry *e = find(v, str(args, "name"), integer(args, "version"));
    if (!e)
        return apx_library_error("not_found");
    char *src = read_source(fd, e), *record = NULL;
    if (!src)
        return apx_library_error(corrupt);
    int cached = 0;
    const char *error = driver->invoke(src, e->tool, args, &record, &cached);
    free(src);
    Buf b = {0};
    if (!error) {
        V *r = record ? apx_json_parse(record, strlen(record)) : NULL;
        if (!str(r, "status"))
            error = limit_error;
        else {
            begin(&b, "invoke_saved", !strcmp(str(r, "status"), "ok"));
            put(&b, ",\"tool\":");
            json(&b, e->tool);
            put(&b, ",\"cached\":");
            put(&b, cached ? "true" : "false");
            put(&b, ",\"execution\":");
            put(&b, record);
            put(&b, "}");
        }
    }
    free(record);
    return finish(&b, error);
}

/* Render the checked entrypoint's types, not guesses based on source text. */
static void type_text(Buf *b, V *t) {
    const char *kind = str(t, "kind");
    if (!kind) {
        b->failed = 1;
        return;
    }
    if (!strcmp(kind, "named"))
        put(b, str(t, "name"));
    else if (!strcmp(kind, "array")) {
        put(b, "[");
        type_text(b, field(t, "items"));
        put(b, "]");
    } else {
        put(b, kind);
        const char *keys[] = {"item", "ok", "error", "values"};
        for (size_t i = 0; i < 4; i++)
            if (field(t, keys[i])) {
                put(b, " ");
                type_text(b, field(t, keys[i]));
            }
    }
}
static const char *make_row(Buf *b, V *args, Entry *head, const char *desc, const char *hash,
                            ApxLibraryFacts *facts) {
    V *c = facts->contract, *contract = field(c, "contract"), *params = field(contract, "parameters");
    Buf in = {0}, out = {0};
    if (count(params))
        type_text(&in, field(item(params, 0), "type"));
    else
        put(&in, "null");
    type_text(&out, field(contract, "return_type"));
    int prev = head ? head->version : 0;
    put(b, "{\"mutation_id\":");
    quote(b, str(args, "mutation_id"));
    put(b, ",\"request_hash\":");
    quote(b, hash);
    put(b, ",\"tool\":{\"name\":");
    quote(b, str(args, "name"));
    put(b, ",\"version\":");
    number(b, prev + 1);
    put(b, ",\"description\":");
    quote(b, desc);
    put(b, ",\"language_version\":");
    quote(b, APX_LANGUAGE_VERSION);
    put(b, ",\"source_text_hash\":");
    quote(b, facts->text_hash);
    put(b, ",\"source_hash\":");
    quote(b, str(c, "source_hash"));
    put(b, ",\"contract_hash\":");
    quote(b, str(c, "contract_hash"));
    put(b, ",\"test_count\":");
    number(b, facts->tests);
    put(b, ",\"previous_version\":");
    number(b, prev);
    put(b, ",\"restored_from\":");
    number(b, integer(args, "target_version"));
    put(b, ",\"contract_changed\":");
    put(b, head && strcmp(str(head->tool, "contract_hash"), str(c, "contract_hash")) ? "true" : "false");
    put(b, ",\"input_type\":");
    quote(b, in.s);
    put(b, ",\"output_type\":");
    quote(b, out.s);
    free(in.s);
    free(out.s);
    if (in.failed || out.failed || in.n > 256 || out.n > 256)
        return limit_error;
    put(b, "},\"contract\":");
    size_t start = b->n;
    json(b, contract);
    if (b->n - start > APX_LIB_CONTRACT)
        return limit_error;
    put(b, ",\"pseudocode\":");
    start = b->n;
    json(b, field(facts->pseudocode, "text"));
    if (b->n - start > APX_LIB_PSEUDO)
        return limit_error;
    put(b, "}");
    return b->failed ? limit_error : NULL;
}
/* Check replay before head comparisons, including after concurrent commits.
 * A successful replay is the ORIGINAL receipt, never an updated view. */
static const char *admission(int fd, View *v, const char *op, V *args, const char *hash, char **answer) {
    for (size_t i = 0; i < v->n; i++) {
        Entry *e = &v->entries[i];
        if (strcmp(e->id, str(args, "mutation_id")))
            continue;
        if (strcmp(hash, str(e->row, "request_hash")))
            return "mutation_conflict";
        /* A previous process may have renamed the catalog and lost its
         * directory sync. Visibility alone is not a durable acknowledgement. */
        if (fsync(fd))
            return "commit_uncertain";
        *answer = receipt(op, e->tool);
        return *answer ? NULL : limit_error;
    }
    Entry *head = find(v, str(args, "name"), 0);
    if (!strcmp(op, "save"))
        return head ? "already_exists" : NULL;
    if (!head)
        return "not_found";
    if (head->version != integer(args, "expected_version"))
        return "version_conflict";
    if (!strcmp(op, "rollback") && integer(args, "target_version") >= head->version)
        return "invalid_target";
    return NULL;
}
static char *mutate(int fd, View *v, const char *op, V *args, V *descriptor,
                    const ApxLibraryDriver *driver) {
    char hash[65], *answer = NULL, *owned = NULL;
    fingerprint(op, args, "", hash);
    if (!*hash)
        return apx_library_error(limit_error);
    const char *error = admission(fd, v, op, args, hash, &answer);
    if (error || answer)
        return error ? apx_library_error(error) : answer;
    const char *source = str(args, "source"), *description = str(args, "description");
    Entry *target = NULL;
    if (!strcmp(op, "rollback")) {
        target = find(v, str(args, "name"), integer(args, "target_version"));
        if (!target)
            return apx_library_error("not_found");
        source = owned = read_source(fd, target);
        if (!source)
            return apx_library_error(corrupt);
        description = str(target->tool, "description");
    }
    /* Do not hold the publication lock while compiling or running tests. */
    ApxLibraryFacts facts = {0};
    error = driver->verify(source, target ? target->tool : NULL, &facts);
    Buf row = {0};
    if (!error)
        error = make_row(&row, args, find(v, str(args, "name"), 0), description, hash, &facts);
    V *parsed = error ? NULL : apx_json_parse(row.s, row.n);
    if (!error && !parsed)
        error = limit_error;
    if (!error)
        error = load(fd, v, 1);
    if (!error) {
        error = admission(fd, v, op, args, hash, &answer);
        if (!error && !answer) {
            answer = receipt(op, field(parsed, "tool"));
            if (!answer || !driver->admit(descriptor, answer))
                error = "invalid_receipt";
            else
                error = apx_library_publish(fd, &v->catalog, source, row.s);
        }
        apx_library_end(fd, &v->catalog);
    }
    free(row.s);
    free(owned);
    if (error) {
        free(answer);
        return apx_library_error(error);
    }
    return answer;
}
/* The driver validates each closed JSON schema first. Enforce byte-level
 * constraints which JSON Schema cannot express (including embedded NUL). */
static int valid(V *args) {
    for (size_t i = 0; i < count(args); i++) {
        const char *k = apx_json_key(args, i);
        if (!k || strlen(k) != apx_json_key_length(args, i))
            return 0;
        V *value = field(args, k);
        if (!strcmp(k, "input") || !strcmp(k, "limits"))
            continue;
        if (apx_json_kind(value) == 4) {
            const char *s = string(value);
            if (!s)
                return 0;
            if ((!strcmp(k, "name") || !strcmp(k, "mutation_id")) && !is_key(s))
                return 0;
            if (!strcmp(k, "description") && !s[strspn(s, " \r\n\t")])
                return 0;
        } else if (apx_json_kind(value) != 2 || apx_json_integer(value) < 1 ||
                   apx_json_integer(value) > 2147483647)
            return 0;
    }
    return 1;
}
char *apx_library_call(int fd, const char *op, V *args, V *descriptor, const ApxLibraryDriver *driver) {
    if (!valid(args))
        return NULL;
    View v;
    const char *error = load(fd, &v, 0);
    if (error)
        return apx_library_error(error);
    /* Rows are an arena-owned, immutable copy; blob reads verify their digest. */
    apx_library_end(fd, &v.catalog);
    if (!strcmp(op, "search")) {
        Buf b = {0};
        begin(&b, op, 1);
        error = page(&b, &v, args, NULL);
        put(&b, "}");
        return finish(&b, error);
    }
    if (!strcmp(op, "inspect"))
        return inspect(fd, &v, args);
    if (!strcmp(op, "diff"))
        return diff(fd, &v, args);
    if (!strcmp(op, "invoke_saved"))
        return invoke(fd, &v, args, driver);
    return mutate(fd, &v, op, args, descriptor, driver);
}
