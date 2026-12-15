/* Optional operator-granted SQLite capability. Include after safe_url(). */
#ifndef APX_SQLITE
#error "sqlite.inc requires APX_SQLITE"
#endif
#include <sqlite3.h>
#include <math.h>
#include <sys/stat.h>
#include <unistd.h>
static char *db_dup(const char *s) {
    if (!s)
        return NULL;
    size_t n = strlen(s) + 1;
    char *p = malloc(n);
    if (p)
        memcpy(p, s, n);
    return p;
}

#define APX_SQLITE_QUERIES 32
#define APX_SQLITE_PARAMS 16
#define APX_SQLITE_ROWS 500
#define APX_SQLITE_BYTES 262144u
#define APX_SQLITE_SQL 4096u

struct SqliteQuery {
    char *name;
    char *sql;
    sqlite3_stmt *stmt;
    char *param_names[APX_SQLITE_PARAMS];
    unsigned char param_types[APX_SQLITE_PARAMS];
    int param_indexes[APX_SQLITE_PARAMS];
    size_t param_n;
    unsigned max_rows;
};
struct SqliteGrant {
    sqlite3 *db;
    struct SqliteQuery queries[APX_SQLITE_QUERIES];
    size_t query_n;
    int64_t deadline;
};

static int db_object(ApxValue *v, const char *const *keys, size_t count) {
    if (apx_json_kind(v) != 6 || apx_json_length(v) != count)
        return 0;
    unsigned seen = 0;
    for (size_t i = 0; i < count; i++) {
        const char *k = apx_json_key(v, i);
        size_t match = count;
        for (size_t j = 0; j < count; j++)
            if (k && strlen(k) == apx_json_key_length(v, i) && !strcmp(k, keys[j]))
                match = j;
        if (match == count || (seen & (1u << match)))
            return 0;
        seen |= 1u << match;
    }
    return 1;
}
static int db_name(const char *s) {
    if (!s || !*s || strlen(s) > 64)
        return 0;
    for (const unsigned char *p = (const unsigned char *)s; *p; p++)
        if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') ||
              *p == '_'))
            return 0;
    return 1;
}
static int db_sqlite_authorizer(void *unused, int action, const char *a, const char *b, const char *db,
                                const char *source) {
    (void)unused;
    (void)a;
    (void)b;
    (void)db;
    (void)source;
    return action == SQLITE_SELECT || action == SQLITE_READ || action == SQLITE_FUNCTION ? SQLITE_OK
                                                                                         : SQLITE_DENY;
}
static int db_timed_out(void *ctx) {
    struct SqliteGrant *g = ctx;
    return apx_http_now() >= g->deadline;
}
static void db_clear(struct SqliteGrant *g) {
    if (!g)
        return;
    for (size_t i = 0; i < g->query_n; i++) {
        struct SqliteQuery *q = &g->queries[i];
        if (q->stmt)
            sqlite3_finalize(q->stmt);
        free(q->name);
        free(q->sql);
        for (size_t j = 0; j < q->param_n; j++)
            free(q->param_names[j]);
    }
    if (g->db)
        sqlite3_close(g->db);
    free(g);
}
static struct SqliteGrant *db_load(ApxValue *policyObject) {
    static const char *const top_keys[] = {"path", "queries"},
                             *const query_keys[] = {"name", "sql", "params", "max_rows"},
                             *const param_keys[] = {"name", "type"};
    const char *path = string(apx_json_get(policyObject, "path"));
    ApxValue *queries = apx_json_get(policyObject, "queries");
    if (!db_object(policyObject, top_keys, 2) || !path || path[0] != '/' || strlen(path) > 4096 ||
        apx_json_kind(queries) != 5 || !apx_json_length(queries) ||
        apx_json_length(queries) > APX_SQLITE_QUERIES)
        return NULL;
    struct stat st;
    if (lstat(path, &st) || !S_ISREG(st.st_mode) || st.st_nlink != 1 ||
        (st.st_uid != geteuid() && st.st_uid != 0) || (st.st_mode & 022))
        return NULL;
    struct SqliteGrant *g = calloc(1, sizeof *g);
    if (!g)
        return NULL;
    if (sqlite3_open_v2(path, &g->db, SQLITE_OPEN_READONLY | SQLITE_OPEN_NOMUTEX | SQLITE_OPEN_NOFOLLOW,
                        NULL) != SQLITE_OK)
        goto bad;
    sqlite3_extended_result_codes(g->db, 1);
    sqlite3_busy_timeout(g->db, 25);
    sqlite3_enable_load_extension(g->db, 0);
    sqlite3_limit(g->db, SQLITE_LIMIT_LENGTH, (int)APX_SQLITE_BYTES);
    sqlite3_limit(g->db, SQLITE_LIMIT_SQL_LENGTH, (int)APX_SQLITE_SQL);
    sqlite3_limit(g->db, SQLITE_LIMIT_COLUMN, 64);
    sqlite3_limit(g->db, SQLITE_LIMIT_EXPR_DEPTH, 64);
    sqlite3_limit(g->db, SQLITE_LIMIT_COMPOUND_SELECT, 16);
    sqlite3_limit(g->db, SQLITE_LIMIT_VARIABLE_NUMBER, APX_SQLITE_PARAMS);
    sqlite3_limit(g->db, SQLITE_LIMIT_ATTACHED, 0);
    if (sqlite3_db_config(g->db, SQLITE_DBCONFIG_TRUSTED_SCHEMA, 0, NULL) != SQLITE_OK ||
        sqlite3_db_config(g->db, SQLITE_DBCONFIG_DEFENSIVE, 1, NULL) != SQLITE_OK ||
        sqlite3_db_readonly(g->db, "main") != 1)
        goto bad;
    if (sqlite3_set_authorizer(g->db, db_sqlite_authorizer, NULL) != SQLITE_OK)
        goto bad;
    for (size_t i = 0; i < apx_json_length(queries); i++) {
        ApxValue *item = apx_json_item(queries, i), *params = apx_json_get(item, "params"),
                 *rows = apx_json_get(item, "max_rows");
        if (!db_object(item, query_keys, 4) || apx_json_kind(params) != 5 ||
            apx_json_length(params) > APX_SQLITE_PARAMS)
            goto bad;
        struct SqliteQuery *q = &g->queries[g->query_n++];
        const char *name = string(apx_json_get(item, "name")), *sql = string(apx_json_get(item, "sql"));
        uint64_t row_limit;
        if (!db_name(name) || !sql || !*sql || strlen(sql) > APX_SQLITE_SQL ||
            !apx_json_unsigned(rows, &row_limit) || !row_limit || row_limit > APX_SQLITE_ROWS)
            goto bad;
        for (size_t j = 0; j + 1 < g->query_n; j++)
            if (!strcmp(name, g->queries[j].name))
                goto bad;
        q->name = db_dup(name);
        q->sql = db_dup(sql);
        q->max_rows = (unsigned)row_limit;
        if (!q->name || !q->sql)
            goto bad;
        for (size_t j = 0; j < apx_json_length(params); j++) {
            ApxValue *pv = apx_json_item(params, j);
            const char *pn = string(apx_json_get(pv, "name")), *pt = string(apx_json_get(pv, "type"));
            if (!db_object(pv, param_keys, 2) || !db_name(pn) || !pt ||
                (strcmp(pt, "int") && strcmp(pt, "text")))
                goto bad;
            for (size_t k = 0; k < q->param_n; k++)
                if (!strcmp(pn, q->param_names[k]))
                    goto bad;
            q->param_names[q->param_n] = db_dup(pn);
            q->param_types[q->param_n] = (unsigned char)(!strcmp(pt, "int") ? 2 : 4);
            if (!q->param_names[q->param_n])
                goto bad;
            q->param_n++;
        }
        const char *tail = NULL;
        int rc = sqlite3_prepare_v3(g->db, q->sql, -1, SQLITE_PREPARE_PERSISTENT, &q->stmt, &tail);
        while (tail && (*tail == ' ' || *tail == '\t' || *tail == '\r' || *tail == '\n'))
            tail++;
        if (rc != SQLITE_OK || !q->stmt || !sqlite3_stmt_readonly(q->stmt) || !tail || *tail)
            goto bad;
        if (sqlite3_bind_parameter_count(q->stmt) != (int)q->param_n)
            goto bad;
        for (size_t j = 0; j < q->param_n; j++) {
            char placeholder[80];
            snprintf(placeholder, sizeof placeholder, ":%s", q->param_names[j]);
            int index = sqlite3_bind_parameter_index(q->stmt, placeholder);
            if (!index)
                goto bad;
            for (size_t k = 0; k < j; k++)
                if (q->param_indexes[k] == index)
                    goto bad;
            q->param_indexes[j] = index;
        }
    }
    return g;
bad:
    db_clear(g);
    return NULL;
}
static void db_close(struct SqliteGrant *g) { db_clear(g); }
static ApxValue *db_column(sqlite3_stmt *stmt, int col) {
    switch (sqlite3_column_type(stmt, col)) {
    case SQLITE_NULL:
        return apx_json_parse("null", 4);
    case SQLITE_INTEGER:
        return apx_int((int64_t)sqlite3_column_int64(stmt, col));
    case SQLITE_FLOAT: {
        double d = sqlite3_column_double(stmt, col);
        if (!isfinite(d))
            return NULL;
        return apx_float(d);
    }
    case SQLITE_TEXT: {
        const unsigned char *s = sqlite3_column_text(stmt, col);
        int n = sqlite3_column_bytes(stmt, col);
        if (n < 0 || !s || !text_utf8((const char *)s, (size_t)n))
            return NULL;
        return apx_string((const char *)s, n);
    }
    default:
        return NULL;
    }
}
static char *db_call(struct SqliteGrant *g, const char *request, size_t max_bytes, int64_t deadline) {
    static const char *const req_keys[] = {"query", "params"};
    if (!g || !request)
        return failure("sqlite_denied");
    size_t req_n = strlen(request);
    if (!req_n || req_n > APX_SQLITE_BYTES)
        return failure("sqlite_request_limit");
    ApxValue *req = apx_json_parse(request, req_n);
    if (!db_object(req, req_keys, 2))
        return failure("sqlite_invalid_request");
    const char *name = string(apx_json_get(req, "query"));
    ApxValue *values = apx_json_get(req, "params");
    if (!name || apx_json_kind(values) != 6)
        return failure("sqlite_invalid_request");
    struct SqliteQuery *q = NULL;
    for (size_t i = 0; i < g->query_n; i++)
        if (!strcmp(name, g->queries[i].name))
            q = &g->queries[i];
    if (!q)
        return failure("sqlite_query_denied");
    if (apx_json_length(values) != q->param_n)
        return failure("sqlite_parameter_mismatch");
    if (max_bytes > APX_SQLITE_BYTES)
        max_bytes = APX_SQLITE_BYTES;
    if (max_bytes < 64)
        return failure("sqlite_result_limit");
    sqlite3_reset(q->stmt);
    sqlite3_clear_bindings(q->stmt);
    for (size_t i = 0; i < q->param_n; i++) {
        ApxValue *v = apx_json_get(values, q->param_names[i]);
        if (!v)
            return failure("sqlite_parameter_mismatch");
        int kind = apx_json_kind(v);
        if (q->param_types[i] == 2) {
            if (kind != 2)
                return failure("sqlite_parameter_type");
            if (sqlite3_bind_int64(q->stmt, q->param_indexes[i], (sqlite3_int64)apx_json_integer(v)) !=
                SQLITE_OK)
                return failure("sqlite_bind_failed");
        } else {
            const char *s = string(v);
            if (!s || strlen(s) > 1024)
                return failure("sqlite_parameter_type");
            if (sqlite3_bind_text(q->stmt, q->param_indexes[i], s, (int)strlen(s), SQLITE_TRANSIENT) !=
                SQLITE_OK)
                return failure("sqlite_bind_failed");
        }
    }
    if (apx_http_now() >= deadline) {
        sqlite3_reset(q->stmt);
        sqlite3_clear_bindings(q->stmt);
        return failure("sqlite_timeout");
    }
    g->deadline = deadline;
    sqlite3_progress_handler(g->db, 1000, db_timed_out, g);
    ApxValue *collected[APX_SQLITE_ROWS];
    unsigned count = 0;
    size_t estimate = 2;
    int rc = SQLITE_OK, too_many_rows = 0;
    while (count < q->max_rows && (rc = sqlite3_step(q->stmt)) == SQLITE_ROW) {
        rc = SQLITE_OK;
        int cols = sqlite3_column_count(q->stmt);
        ApxValue *row = apx_record_new("sqlite_row", cols);
        if (cols < 0 || cols > 64 || !row) {
            rc = SQLITE_ERROR;
            break;
        }
        for (int c = 0; c < cols; c++) {
            const char *label = sqlite3_column_name(q->stmt, c);
            if (!label || !db_name(label)) {
                rc = SQLITE_ERROR;
                break;
            }
            for (int d = 0; d < c; d++)
                if (!strcmp(label, sqlite3_column_name(q->stmt, d)))
                    rc = SQLITE_ERROR;
            size_t cell = 8 + strlen(label);
            if (sqlite3_column_type(q->stmt, c) == SQLITE_TEXT)
                cell += (size_t)sqlite3_column_bytes(q->stmt, c);
            else
                cell += 24;
            if (cell > max_bytes - estimate) {
                rc = SQLITE_TOOBIG;
                break;
            }
            estimate += cell;
            ApxValue *value = db_column(q->stmt, c);
            if (!value || rc != SQLITE_OK) {
                rc = SQLITE_ERROR;
                break;
            }
            /* Column names belong to SQLite and can be invalidated by reset. */
            ApxValue *key = apx_string(label, (int64_t)strlen(label));
            apx_record_put(row, c, apx_json_string(key), value);
        }
        if (rc != SQLITE_OK)
            break;
        collected[count++] = row;
        if (apx_http_now() >= deadline) {
            rc = SQLITE_INTERRUPT;
            break;
        }
    }
    if (count == q->max_rows && rc == SQLITE_OK) {
        rc = sqlite3_step(q->stmt);
        if (rc == SQLITE_ROW) {
            too_many_rows = 1;
            rc = SQLITE_TOOBIG;
        }
    }
    sqlite3_reset(q->stmt);
    sqlite3_clear_bindings(q->stmt);
    sqlite3_progress_handler(g->db, 0, NULL, NULL);
    if (rc != SQLITE_DONE)
        return failure(rc == SQLITE_INTERRUPT ? "sqlite_timeout"
                       : too_many_rows        ? "sqlite_row_limit"
                       : rc == SQLITE_TOOBIG  ? "sqlite_result_limit"
                                              : "sqlite_query_failed");
    ApxValue *result = apx_array_new((int64_t)count);
    for (unsigned i = 0; i < count; i++)
        apx_array_put(result, (int64_t)i, collected[i]);
    char *encoded = apx_json_encode(result);
    if (!encoded)
        return failure("sqlite_result_encode_failed");
    if (strlen(encoded) > max_bytes) {
        free(encoded);
        return failure("sqlite_result_limit");
    }
    ApxValue *value = apx_string(encoded, (int64_t)strlen(encoded));
    free(encoded);
    return success(value);
}
