/* Linux loopback TCP launch profile. This translation unit is linked only
 * for build --server. The supervisor never calls a user function or parses
 * application data. Each child gets one stream and the normal worker filter. */
#include <netinet/in.h>
#include <poll.h>
#include <sys/signalfd.h>
#include <time.h>

enum { TCP_SLOTS = 32, TCP_BYTE_LIMIT = 8388608 };
struct TcpGrant {
    unsigned port, workers, ms, input, output;
    const char *asset_root;
    int argc;
    char **argv;
};
struct TcpJob {
    pid_t pid;
    int stream;
    int64_t deadline;
};

static int tcp_number(const char *s, unsigned max, unsigned *out) {
    if (!s || !*s) return 0;
    unsigned n = 0;
    for (; *s; ++s) {
        if (*s < '0' || *s > '9') return 0;
        n = n * 10 + (unsigned)(*s - '0'); /* n was at most TCP_BYTE_LIMIT */
        if (n > max) return 0;
    }
    *out = n;
    return 1;
}

static int tcp_options(int argc, char **argv, struct TcpGrant *g) {
    struct Option { const char *name; unsigned *value, max; int seen; } opts[] = {
        {"--bind", NULL, 0, 0}, {"--port", &g->port, 65535, 0},
        {"--workers", &g->workers, TCP_SLOTS, 0}, {"--timeout-ms", &g->ms, 30000, 0},
        {"--max-input-bytes", &g->input, TCP_BYTE_LIMIT, 0},
        {"--max-output-bytes", &g->output, TCP_BYTE_LIMIT, 0}
    };
    size_t count = sizeof opts / sizeof *opts;
    for (int i = 1; i < argc; i += 2) {
        if (!strcmp(argv[i], "--")) {
            g->argc = argc - i - 1;
            g->argv = argv + i + 1;
            for (int j = 0; j < g->argc; j++)
                if (!valid_utf8((unsigned char *)g->argv[j], strlen(g->argv[j]))) return 0;
            break;
        }
        if (!strcmp(argv[i], "--asset-root")) {
            if (g->asset_root || i + 1 == argc || !*argv[i + 1]) return 0;
            g->asset_root = argv[i + 1];
            continue;
        }
        size_t j = 0;
        while (j < count && strcmp(argv[i], opts[j].name)) ++j;
        if (j == count || opts[j].seen || i + 1 == argc) return 0;
        opts[j].seen = 1;
        if (!opts[j].value) {
            if (strcmp(argv[i + 1], "127.0.0.1")) return 0;
        } else if (!tcp_number(argv[i + 1], opts[j].max, opts[j].value)) return 0;
    }
    return opts[0].seen && opts[1].seen && (!g->port || g->port >= 1024) &&
           g->workers && g->ms && g->input && g->output;
}

static int64_t tcp_now(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t)) return -1;
    return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

static void tcp_worker(int client, int sink, pid_t owner, const struct TcpGrant *g) {
    if (prctl(PR_SET_PDEATHSIG, SIGKILL) || getppid() != owner ||
        dup2(client, 0) < 0 || dup2(client, 1) < 0 || dup2(sink, 2) < 0) _exit(71);
    tcp_in_left = g->input;
    tcp_out_left = g->output;
    /* app_execute drops every other descriptor before sandbox and entry. */
    _exit(app_execute(g->argc, g->argv));
}

static void tcp_finish(struct TcpJob *job) {
    /* An immediate close with unread data can reset an already sent reply.
     * The owner retains one descriptor until worker exit. Send FIN first and
     * discard only already-queued bytes, with a fixed work bound. Never wait
     * for a peer to close or expand the worker's permitted syscalls. */
    (void)shutdown(job->stream, SHUT_WR);
    char discard[8192];
    for (int i = 0; i < 16; i++)
        if (recv(job->stream, discard, sizeof discard, MSG_DONTWAIT) <= 0) break;
    close(job->stream);
    job->pid = 0;
}

static void tcp_reap(struct TcpJob *job) {
    int status;
    if (!job->pid) return;
    /* Only this single-threaded owner reaps children; an unreaped child still
     * reserves its PID even if it exits just before the deadline. */
    (void)kill(job->pid, SIGKILL);
    while (waitpid(job->pid, &status, 0) < 0 && errno == EINTR) {}
    tcp_finish(job);
}

static int tcp_dispatch(int listener, int sigfd, int sink, const struct TcpGrant *g,
                        struct TcpJob *jobs) {
    const pid_t owner = getpid();
    for (;;) {
        int64_t now = tcp_now();
        if (now < 0) return 71;
        int timeout = -1;
        struct TcpJob *slot = NULL;
        for (unsigned i = 0; i < g->workers; i++) {
            struct TcpJob *j = &jobs[i];
            if (j->pid) {
                pid_t done = waitpid(j->pid, NULL, WNOHANG);
                if (done == j->pid) tcp_finish(j);
                else if (done < 0 && errno != EINTR) {
                    if (errno == ECHILD) tcp_finish(j);
                    return 71;
                } else if (j->deadline <= now) tcp_reap(j);
            }
            if (!j->pid) slot = j;
            else if (timeout < 0 || j->deadline - now < timeout) timeout = (int)(j->deadline - now);
        }
        /* When full, leave connections on the bounded kernel backlog. No
         * accept loop spins waiting for capacity, and no user-space queue. */
        struct pollfd waiters[] = {{sigfd, POLLIN, 0}, {slot ? listener : -1, POLLIN, 0}};
        int ready = poll(waiters, 2, timeout);
        if (ready < 0 && errno == EINTR) continue;
        if (ready < 0) return 71;
        if (!ready) continue;
        if (waiters[0].revents) {
            struct signalfd_siginfo sig;
            if (read(sigfd, &sig, sizeof sig) != (ssize_t)sizeof sig) return 71;
            if (sig.ssi_signo == SIGINT || sig.ssi_signo == SIGTERM) return 0;
            continue;
        }
        if (!slot || !(waiters[1].revents & POLLIN)) return 71;
        int client = accept4(listener, NULL, NULL, SOCK_CLOEXEC);
        if (client < 0) {
            if (errno == EAGAIN || errno == ECONNABORTED || errno == EINTR) continue;
            return 71;
        }
        now = tcp_now();
        if (now < 0) { close(client); return 71; }
        pid_t pid = fork();
        if (!pid) tcp_worker(client, sink, owner, g);
        if (pid < 0) { close(client); return 71; }
        slot->stream = client;
        slot->pid = pid;
        slot->deadline = now + g->ms;
    }
}

static int tcp_main(int argc, char **argv) {
    struct TcpGrant g = {.workers = 4, .ms = 5000, .input = 1048576, .output = 1048576};
    if (!tcp_options(argc, argv, &g)) {
        fputs("Usage: SERVER --bind 127.0.0.1 --port 0|1024..65535 [--asset-root DIR] [--workers N] "
              "[--timeout-ms N] [--max-input-bytes N] [--max-output-bytes N] [-- ARGS...]\n", stderr);
        return 64;
    }
    /* Require intact operator channels. A private descriptor must never alias
     * the readiness stream, a missing standard channel, or the host broker. */
    for (int fd = 0; fd < 3; fd++) if (fcntl(fd, F_GETFD) < 0) return 71;
    struct rlimit no_core = {0, 0};
    if (syscall(SYS_close_range, 3u, ~0u, 0) || setrlimit(RLIMIT_CORE, &no_core)) return 71;
    if (g.asset_root && !asset_load(g.asset_root)) {
        fputs("cannot load asset root: use a dedicated directory of regular files\n", stderr);
        return 64;
    }
    sigset_t signals;
    sigemptyset(&signals);
    sigaddset(&signals, SIGINT);
    sigaddset(&signals, SIGTERM);
    sigaddset(&signals, SIGCHLD);
    if (sigprocmask(SIG_BLOCK, &signals, NULL) || signal(SIGCHLD, SIG_DFL) == SIG_ERR ||
        signal(SIGINT, SIG_DFL) == SIG_ERR || signal(SIGTERM, SIG_DFL) == SIG_ERR ||
        signal(SIGPIPE, SIG_IGN) == SIG_ERR) return 71;
    int sigfd = signalfd(-1, &signals, SFD_CLOEXEC);
    int sink = open("/dev/null", O_WRONLY | O_CLOEXEC);
    int listener = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (listener < 0 || sigfd < 0 || sink < 0) return 71;
    struct sockaddr_in addr = {.sin_family = AF_INET, .sin_port = htons(g.port),
                               .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
    socklen_t len = sizeof addr;
    int yes = 1;
    if (setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes) ||
        bind(listener, (struct sockaddr *)&addr, sizeof addr) || listen(listener, (int)g.workers) ||
        getsockname(listener, (struct sockaddr *)&addr, &len)) {
        perror("loopback listener");
        return 71;
    }
    if (printf("{\"address\":\"127.0.0.1\",\"port\":%u}\n", (unsigned)ntohs(addr.sin_port)) < 0 ||
        fflush(stdout)) return 71;
    struct TcpJob jobs[TCP_SLOTS] = {{0}};
    int code = tcp_dispatch(listener, sigfd, sink, &g, jobs);
    close(listener);
    for (unsigned i = 0; i < g.workers; i++) tcp_reap(&jobs[i]);
    close(sigfd);
    close(sink);
    return code;
}
