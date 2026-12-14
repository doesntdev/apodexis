/* Exercise the public stdio protocol, not an in-process approximation. */
#define _GNU_SOURCE
#include "../runtime/apx_runtime.h"
#include "../compiler/apx_hash.h"
#include <assert.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

typedef struct {
    pid_t pid;
    FILE *in, *out;
    int id;
} Server;
typedef ApxValue V;
#define get apx_json_get
#define len apx_json_length
#define num(v, k) apx_json_integer(get(v, k))
#define str(v, k) apx_json_string(get(v, k))
#define equal(v, k, s) (str(v, k) && !strcmp(str(v, k), s))
#define OK(v) equal(v, "status", "ok")
#define LIMITS "{\"fuel\":100000,\"max_input_bytes\":65536,\"max_output_bytes\":65536}"
static char root[4096], bin[4096];
static char *readfile(const char *path) {
    FILE *f = fopen(path, "rb");
    assert(f && !fseek(f, 0, SEEK_END));
    long n = ftell(f);
    assert(n >= 0 && n < 3000000);
    rewind(f);
    char *s = calloc(n + 1, 1);
    assert(s && fread(s, 1, n, f) == (size_t)n && !fclose(f));
    return s;
}
static void send_rpc(Server *s, const char *method, const char *params) {
    assert(fprintf(s->in, "{\"jsonrpc\":\"2.0\",\"id\":%d,\"method\":\"%s\",\"params\":%s}\n", ++s->id,
                   method, params) > 0 &&
           !fflush(s->in));
}
static V *recv_rpc(Server *s) {
    char *line = NULL;
    size_t cap = 0;
    ssize_t n = getline(&line, &cap, s->out);
    assert(n > 0 && n <= 4194304);
    apx_json_reset();
    V *v = apx_json_parse(line, n);
    free(line);
    assert(v && num(v, "id") == s->id);
    return v;
}
static V *rpc(Server *s, const char *method, const char *params) {
    send_rpc(s, method, params);
    return recv_rpc(s);
}
static Server start(int alias, int enabled) {
    int in[2], out[2];
    assert(!pipe2(in, O_CLOEXEC) && !pipe2(out, O_CLOEXEC));
    pid_t pid = fork();
    assert(pid >= 0);
    if (!pid) {
        assert(dup2(in[0], 0) >= 0 && dup2(out[1], 1) >= 0);
        assert(!setenv("APX_MCP_MAX_ARTIFACTS", "1", 1));
        if (alias < 0) {
            const char *fault = getenv("APX_TEST_FSYNC_DRIVER");
            assert(fault);
            execl(fault, fault, "mcp", "--library", root, (char *)NULL);
        } else if (alias)
            execl(bin, bin, enabled ? "--library" : NULL, root, (char *)NULL);
        else {
            const char *p = getenv("APX_TEST_DRIVER");
            if (!p)
                p = "bin/apodexis";
            execl(p, p, "mcp", enabled ? "--library" : NULL, root, (char *)NULL);
        }
        _exit(126);
    }
    close(in[0]);
    close(out[1]);
    Server s = {pid, fdopen(in[1], "w"), fdopen(out[0], "r"), 0};
    assert(s.in && s.out);
    V *v = rpc(&s, "initialize", "{}");
    assert(get(v, "result"));
    assert(fputs("{\"jsonrpc\":\"2.0\",\"method\":\"notifications/initialized\"}\n", s.in) >= 0);
    v = get(get(rpc(&s, "tools/list", "{}"), "result"), "tools");
    size_t tool_count = len(v);
    assert(tool_count == (enabled ? 20u : 13u));
    if (enabled) {
        const char *names[] = {"apodexis_save",         "apodexis_search", "apodexis_inspect",
                               "apodexis_invoke_saved", "apodexis_update", "apodexis_diff",
                               "apodexis_rollback"};
        for (int i = 0; i < 7; i++) {
            V *t = apx_json_item(v, 13 + i);
            assert(equal(t, "name", names[i]) && get(t, "inputSchema") && get(t, "outputSchema"));
        }
    }
    return s;
}
static void stop(Server *s) {
    int status;
    fclose(s->in);
    fclose(s->out);
    assert(waitpid(s->pid, &status, 0) == s->pid && WIFEXITED(status) && WEXITSTATUS(status) == 0);
}
static void send_call(Server *s, const char *name, const char *args) {
    char *p;
    assert(asprintf(&p, "{\"name\":\"apodexis_%s\",\"arguments\":%s}", name, args) > 0);
    send_rpc(s, "tools/call", p);
    free(p);
}
static V *result(Server *s) {
    V *v = recv_rpc(s), *r = get(v, "result"), *c = get(r, "structuredContent");
    if (!c) {
        fprintf(stderr, "unexpected protocol error for request %d\n", s->id);
        abort();
    }
    const char *text = str(apx_json_item(get(r, "content"), 0), "text");
    assert(text);
    char *a = apx_json_encode(c), *b = apx_json_encode(apx_json_parse(text, strlen(text)));
    assert(a && b && !strcmp(a, b));
    free(a);
    free(b);
    assert(num(r, "isError") == !OK(c));
    return c;
}
static V *call(Server *s, const char *op, const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    char *p;
    assert(vasprintf(&p, fmt, args) > 0);
    va_end(args);
    send_call(s, op, p);
    free(p);
    return result(s);
}
static void invalid(Server *s, const char *op, const char *args) {
    send_call(s, op, args);
    V *v = recv_rpc(s);
    assert(num(get(v, "error"), "code") == -32602);
}
static char *proposal(const char *name, const char *id, int version, const char *body) {
    char *source = apx_json_encode(apx_string(body, strlen(body))), *p, expected[80] = "";
    assert(source);
    if (version)
        snprintf(expected, sizeof expected, ",\"expected_version\":%d", version);
    assert(asprintf(&p,
                    "{\"name\":\"%s\",\"mutation_id\":\"%s\",\"description\":\"Check service "
                    "\\\"rules\\\"\\n\",\"source\":%s%s}",
                    name, id, source, expected) > 0);
    free(source);
    return p;
}
static V *invoke(Server *s, const char *name, int version, const char *input) {
    return call(s, "invoke_saved", "{\"name\":\"%s\",\"version\":%d,\"input\":%s,\"limits\":" LIMITS "}",
                name, version, input);
}
static void expect_version(V *r, int version) {
    if (!OK(r))
        fprintf(stderr, "library refused: %s\n", str(r, "error"));
    assert(OK(r) && num(get(r, "tool"), "version") == version);
}
static const char inc[] = "M inc\nF main n:i64->i64\n  R (+ n 1)\nX one\n  A (= (main 1) 2)\n";
static const char hello[] = "M hi\nF main->str\n  R \"Hello\"\nX hi\n  A (= (main) \"Hello\")\n";
static void lifecycle(void) {
    Server s = start(1, 0);
    invalid(&s, "search", "{}");
    stop(&s);
    s = start(1, 1);
    V *v = call(&s, "capabilities", "{}");
    assert(len(get(v, "mcp_tools")) == 20 && num(get(v, "library"), "max_versions") == 1024);
    v = call(&s, "search", "{}");
    assert(OK(v) && !len(get(v, "tools")));
    char *source = readfile("examples/config_validator.apx"),
         *first = proposal("validator", "save-1", 0, source);
    v = call(&s, "save", "%s", first);
    expect_version(v, 1);
    assert(num(get(v, "tool"), "test_count") == 13);
    char *receipt = apx_json_encode(v);
    assert(receipt);
    stop(&s);
    s = start(0, 1);
    v = call(&s, "search",
             "{\"query\":\"SERVICE\",\"input_type\":\"str\",\"output_type\":\"Validation\"}");
    assert(len(get(v, "tools")) == 1 && equal(apx_json_item(get(v, "tools"), 0), "name", "validator"));
    v = call(&s, "search", "{\"input_type\":\"bool\"}");
    assert(!len(get(v, "tools")));
    v = call(&s, "inspect", "{\"name\":\"validator\"}");
    expect_version(v, 1);
    assert(equal(v, "source", source) && str(v, "pseudocode") && get(v, "contract") &&
           len(get(v, "history")) == 1 && equal(v, "permissions", "denied"));
    char *good = readfile("examples/config-validator/valid.input.json");
    good[strcspn(good, "\r\n")] = 0;
    char *large = strdup(good), *p = strstr(large, "1000,");
    assert(p);
    char *bad;
    *p = 0;
    assert(asprintf(&bad, "%s250000%s", large, p + 4) > 0);
    free(large);
    v = invoke(&s, "validator", 1, good);
    expect_version(v, 1);
    assert(!num(v, "cached") && num(get(get(v, "execution"), "output"), "valid"));
    v = invoke(&s, "validator", 1, "\"{}\"");
    expect_version(v, 1);
    assert(num(v, "cached") && !num(get(get(v, "execution"), "output"), "valid"));
    p = strstr(source, "100 300000");
    assert(p);
    p[4] = '2';
    char *second = proposal("validator", "upd-2", 1, source);
    v = call(&s, "update", "%s", second);
    expect_version(v, 2);
    assert(!num(get(v, "tool"), "contract_changed"));
    v = invoke(&s, "validator", 1, bad);
    expect_version(v, 1);
    assert(num(get(get(v, "execution"), "output"), "valid"));
    v = invoke(&s, "validator", 2, bad);
    expect_version(v, 2);
    assert(!num(get(get(v, "execution"), "output"), "valid"));
    v = call(&s, "diff", "{\"name\":\"validator\",\"from_version\":1,\"to_version\":2}");
    assert(OK(v) && strstr(str(v, "removed"), "300000") && strstr(str(v, "added"), "200000") &&
           !num(v, "contract_changed"));
    const char *roll =
        "{\"name\":\"validator\",\"mutation_id\":\"roll\",\"expected_version\":2,\"target_version\":1}";
    v = call(&s, "rollback", "%s", roll);
    expect_version(v, 3);
    assert(num(get(v, "tool"), "restored_from") == 1);
    stop(&s);
    s = start(1, 1);
    v = call(&s, "save", "%s", first);
    char *again = apx_json_encode(v);
    assert(!strcmp(receipt, again));
    free(again);
    free(receipt);
    v = call(&s, "update", "%s", second);
    expect_version(v, 2);
    v = call(&s, "rollback", "%s", roll);
    expect_version(v, 3);
    v = call(&s, "inspect", "{\"name\":\"validator\",\"limit\":1}");
    expect_version(v, 3);
    assert(len(get(v, "history")) == 1);
    char *cursor = strdup(str(v, "next_cursor"));
    v = call(&s, "inspect", "{\"name\":\"validator\",\"limit\":1,\"cursor\":\"%s\"}", cursor);
    assert(num(apx_json_item(get(v, "history"), 0), "version") == 2);
    free(cursor);
    for (int i = 1; i <= 3; i++) {
        v = invoke(&s, "validator", i, bad);
        expect_version(v, i);
        assert(num(get(get(v, "execution"), "output"), "valid") == (i != 2));
    }
    char *stale = proposal("validator", "new-id", 1, inc);
    v = call(&s, "update", "%s", stale);
    assert(equal(v, "error", "version_conflict"));
    free(stale);
    char *conflict = proposal("another", "save-1", 0, inc);
    v = call(&s, "save", "%s", conflict);
    assert(equal(v, "error", "mutation_conflict"));
    free(conflict);
    free(good);
    free(bad);
    free(source);
    free(first);
    free(second);
    stop(&s);
    puts("library: validator save, restart, search, exact read, invoke, update, diff, rollback, replay "
         "PASS");
}

static void rejected(Server *s, const char *src, const char *why) {
    char *p = proposal("rejected", "unused", 0, src);
    V *v = call(s, "save", "%s", p);
    free(p);
    assert(equal(v, "error", why));
    v = call(s, "inspect", "{\"name\":\"rejected\"}");
    assert(equal(v, "error", "not_found"));
}
static void restrictions(void) {
    Server s = start(0, 1);
    invalid(&s, "save",
            "{\"name\":\"../out\",\"source\":\"a\",\"description\":\"a\",\"mutation_id\":\"b\"}");
    invalid(&s, "inspect", "{\"name\":\"validator\\u0000x\"}");
    invalid(&s, "inspect", "{\"name\":\"validator\",\"version\":0}");
    invalid(&s, "invoke_saved", "{\"name\":\"validator\",\"input\":null,\"limits\":" LIMITS "}");
    invalid(&s, "invoke_saved",
            "{\"name\":\"validator\",\"version\":1,\"input\":null,\"limits\":" LIMITS
            ",\"capabilities\":{}}");
    invalid(&s, "search", "{\"limit\":17}");
    invalid(&s, "search", "{\"path\":\".\"}");
    rejected(&s, "M untested\nF main->i64\n  R 1\n", "tests_required");
    rejected(&s, "M fail\nF main->i64\n  R 1\nX wrong\n  A (= (main) 2)\n", "verification_failed");
    rejected(&s, "M lib\nF helper->i64\n  R 1\nX one\n  A (= (helper) 1)\n", "invalid_entrypoint");
    rejected(&s, "M arity\nF main a:i64 b:i64->i64\n  R (+ a b)\nX three\n  A (= (main 1 2) 3)\n",
             "invalid_entrypoint");
    char *a = proposal("inc", "inc-1", 0, inc);
    assert(fprintf(s.in,
                   "{\"jsonrpc\":\"2.0\",\"method\":\"tools/"
                   "call\",\"params\":{\"name\":\"apodexis_save\",\"arguments\":%s}}\n",
                   a) > 0);
    V *v = call(&s, "inspect", "{\"name\":\"inc\"}");
    assert(equal(v, "error", "not_found"));
    v = call(&s, "save", "%s", a);
    expect_version(v, 1);
    free(a);
    char *dup = proposal("inc", "dup", 0, hello);
    v = call(&s, "save", "%s", dup);
    assert(equal(v, "error", "already_exists"));
    free(dup);
    v = call(&s, "compile", "{\"source\":\"M handle\\nF main->i64\\n  R 7\\n\"}");
    assert(OK(v));
    char *handle = strdup(str(v, "artifact_id"));
    v = call(&s, "invoke_saved",
             "{\"name\":\"inc\",\"version\":1,\"input\":3,\"limits\":{\"fuel\":0,\"max_input_bytes\":"
             "null,\"max_output_bytes\":null}}");
    assert(!OK(v) && get(get(v, "execution"), "diagnostic"));
    v = invoke(&s, "inc", 1, "9");
    assert(num(get(v, "execution"), "output") == 10 && num(v, "cached"));
    v = invoke(&s, "inc", 2, "3");
    assert(equal(v, "error", "not_found"));
    const char *denied = "M denied_http\nF main->result str str\n  R (http_request \"{}\")\nX denied\n  "
                         "A (= (main) (err \"capability_denied\"))\n";
    char *host = proposal("net", "net-1", 0, denied);
    v = call(&s, "save", "%s", host);
    expect_version(v, 1);
    free(host);
    v = invoke(&s, "net", 1, "null");
    expect_version(v, 1);
    assert(equal(get(get(v, "execution"), "output"), "error", "capability_denied"));
    v = call(&s, "invoke", "{\"artifact_id\":\"%s\",\"input\":null,\"limits\":" LIMITS "}", handle);
    assert(num(v, "output") == 7);
    v = call(&s, "release", "{\"artifact_id\":\"%s\"}", handle);
    assert(OK(v));
    free(handle);
    v = call(&s, "search", "{\"limit\":1}");
    assert(equal(apx_json_item(get(v, "tools"), 0), "name", "inc"));
    char *cursor = strdup(str(v, "next_cursor"));
    v = call(&s, "search", "{\"limit\":1,\"cursor\":\"%s\"}", cursor);
    assert(equal(apx_json_item(get(v, "tools"), 0), "name", "net"));
    v = call(&s, "search", "{\"limit\":1,\"query\":\"net\",\"cursor\":\"%s\"}", cursor);
    assert(equal(v, "error", "stale_cursor"));
    /* Drop a successful reply. EOF causes the real server to finish handling
     * its one queued request; the client never consumes that response. */
    a = proposal("inc", "change", 1, hello);
    send_call(&s, "update", a);
    fclose(s.in);
    int status;
    assert(waitpid(s.pid, &status, 0) == s.pid && WIFEXITED(status) && !WEXITSTATUS(status));
    fclose(s.out);
    s = start(1, 1);
    v = call(&s, "update", "%s", a);
    expect_version(v, 2);
    assert(num(get(v, "tool"), "contract_changed"));
    free(a);
    v = call(&s, "inspect", "{\"name\":\"inc\"}");
    assert(len(get(v, "history")) == 2);
    v = call(&s, "search", "{\"limit\":1,\"cursor\":\"%s\"}", cursor);
    assert(equal(v, "error", "stale_cursor"));
    free(cursor);
    v = call(&s, "diff", "{\"name\":\"inc\",\"from_version\":1,\"to_version\":2}");
    assert(num(v, "contract_changed") && equal(v, "removed", inc) && equal(v, "added", hello));
    Server other = start(0, 1);
    a = proposal("inc", "race-a", 2, inc);
    char *b = proposal("inc", "race-b", 2, denied);
    send_call(&s, "update", a);
    send_call(&other, "update", b);
    free(a);
    free(b);
    v = result(&s);
    int won = OK(v);
    assert((won && num(get(v, "tool"), "version") == 3) || equal(v, "error", "version_conflict"));
    v = result(&other);
    assert(won ? equal(v, "error", "version_conflict") : OK(v));
    stop(&other);
    v = call(&s, "inspect", "{\"name\":\"inc\"}");
    expect_version(v, 3);
    assert(equal(v, "source", won ? inc : denied));
    stop(&s);
    puts("library: rejection, denied effects, handles, pagination, lost reply and writer race PASS");
}
static void write_exact(const char *file, const char *s) {
    FILE *f = fopen(file, "wb");
    assert(f && fwrite(s, 1, strlen(s), f) == strlen(s) && !fclose(f));
}
static void integrity(void) {
    Server s = start(0, 1);
    V *v = invoke(&s, "inc", 1, "7");
    expect_version(v, 1);
    char file[4300], digest[65];
    apx_sha256(inc, strlen(inc), digest);
    snprintf(file, sizeof file, "%s/%s", root, digest);
    char *actual = readfile(file);
    assert(!strcmp(actual, inc));
    free(actual);
    write_exact(file, hello);
    v = invoke(&s, "inc", 1, "7");
    assert(equal(v, "error", "corrupt_library"));
    write_exact(file, inc);
    v = invoke(&s, "inc", 1, "7");
    assert(OK(v) && num(v, "cached") && num(get(v, "execution"), "output") == 8);
    snprintf(file, sizeof file, "%s/catalog", root);
    char *base = readfile(file);
    /* Produce two intact historical snapshots, independently re-checksummed.
     * A different language identity and a changed compiled contract are distinct. */
    for (int i = 0; i < 2; i++) {
        char *copy = strdup(base), *json = strchr(copy, '\n') + 1,
             *tool = strstr(json, "\"name\":\"inc\"");
        assert(tool);
        char *key = i ? "\"contract_hash\":\"apxc1:" : "\"language_version\":\"";
        char *p = strstr(tool, key);
        assert(p);
        p += strlen(key);
        *p = *p == '0' ? '1' : '0';
        apx_sha256(json, strlen(json), digest);
        memcpy(copy + 6, digest, 64);
        write_exact(file, copy);
        free(copy);
        v = call(&s, "inspect", "{\"name\":\"inc\",\"version\":1}");
        assert(OK(v) && equal(v, "source", inc));
        v = invoke(&s, "inc", 1, "4");
        assert(equal(v, "error", "incompatible_version"));
        v = call(
            &s, "rollback",
            "{\"name\":\"inc\",\"expected_version\":3,\"target_version\":1,\"mutation_id\":\"old\"}");
        assert(equal(v, "error", "incompatible_version"));
        v = call(&s, "inspect", "{\"name\":\"inc\"}");
        expect_version(v, 3);
    }
    free(base);
    char *p = proposal("inc", "migrate", 3, inc);
    v = call(&s, "update", "%s", p);
    free(p);
    expect_version(v, 4);
    v = invoke(&s, "inc", 4, "12");
    assert(num(get(v, "execution"), "output") == 13);
    v = invoke(&s, "inc", 1, "12");
    assert(equal(v, "error", "incompatible_version"));
    stop(&s);
    puts("library: warm integrity, language/contract refusal and explicit migration PASS");
}

static void wire_limits(void) {
    Server s = start(1, 1);
    char args[8192];
    size_t used =
        snprintf(args, sizeof args, "{\"name\":\"inc\",\"version\":4,\"limits\":" LIMITS ",\"input\":{");
    for (unsigned k = 0; k < 257; k++)
        used += (size_t)snprintf(args + used, sizeof args - used, "%s\"k%u\":0", k ? "," : "", k);
    assert(used + 3 < sizeof args);
    strcpy(args + used, "}}");
    send_call(&s, "invoke_saved", args);
    V *v = recv_rpc(&s);
    assert(num(get(v, "error"), "code") == -32000);
    assert(get(rpc(&s, "ping", "{}"), "result"));
    v = invoke(&s, "inc", 4, "100");
    assert(num(get(v, "execution"), "output") == 101);
    /* A long escaped value needs to fit twice (structured and text). */
    const char *echo = "M echo\nF main s:str->str\n  R s\nX small\n  A (= (main \"hi\") \"hi\")\n";
    char *src = proposal("echo", "echo-1", 0, echo);
    v = call(&s, "save", "%s", src);
    free(src);
    expect_version(v, 1);
    char *request = malloc(1500000);
    assert(request);
    strcpy(request, "{\"name\":\"echo\",\"version\":1,\"limits\":{\"fuel\":1000,\"max_input_bytes\":"
                    "null,\"max_output_bytes\":null},\"input\":\"");
    char *data = request + strlen(request);
    for (size_t i = 0; i < 700000; i++)
        memcpy(data + 2 * i, "\\\"", 2);
    strcpy(data + 1400000, "\"}");
    v = call(&s, "invoke_saved", "%s", request);
    assert(equal(v, "error", "resource_limit"));
    strcpy(data + 1000000, "\"}");
    v = call(&s, "invoke_saved", "%s", request);
    assert(OK(v) && len(get(get(v, "execution"), "output")) == 500000);
    free(request);
    stop(&s);
    puts("library: bounded JSON work, escaped frames and recovery PASS");
}

static void uncertain_commit(void) {
    /* Reuse a known source blob so only the catalog needs replacement. */
    char *p = proposal("sync", "sync-1", 0, inc);
    Server s = start(-1, 1);
    for (int attempt = 0; attempt < 2; attempt++) {
        V *reply = call(&s, "save", "%s", p);
        assert(equal(reply, "error", "commit_uncertain"));
    }
    stop(&s);
    s = start(1, 1);
    V *reply = call(&s, "save", "%s", p);
    expect_version(reply, 1);
    free(p);
    reply = call(&s, "inspect", "{\"name\":\"sync\"}");
    assert(len(get(reply, "history")) == 1 && equal(reply, "source", inc));
    stop(&s);
    puts("library: failed directory sync, uncertain replay and durable confirmation PASS");
}

int main(void) {
    signal(SIGPIPE, SIG_IGN);
    assert(getcwd(root, sizeof root) && strlen(root) < 4000);
    strcat(root, "/.build/lib-mcp-XXXXXX");
    assert(mkdtemp(root));
    const char *alias = getenv("APX_TEST_ALIAS");
    snprintf(bin, sizeof bin, "%s", alias ? alias : "bin/apx-mcp");
    lifecycle();
    restrictions();
    integrity();
    wire_limits();
    if (getenv("APX_TEST_FSYNC_DRIVER"))
        uncertain_commit();
    apx_json_reset();
    DIR *d = opendir(root);
    assert(d);
    struct dirent *e;
    while ((e = readdir(d)))
        if (strcmp(e->d_name, ".") && strcmp(e->d_name, ".."))
            assert(!unlinkat(dirfd(d), e->d_name, 0));
    closedir(d);
    assert(!rmdir(root));
    return 0;
}
