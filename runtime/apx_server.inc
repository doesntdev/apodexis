/* Linux loopback TCP launch profile. This translation unit is linked only
 * for build --server. The supervisor never calls a user function or parses
 * application data. Each child gets one stream and the normal worker filter. */
#include <netinet/in.h>
#include <poll.h>
#include <sys/signalfd.h>
#include <time.h>

enum { TCP_SLOTS = 32, TCP_CONNECTIONS = 256, TCP_BYTE_LIMIT = 8388608 };
struct TcpGrant {
    unsigned port, workers, ms, input, output, connections;
    const char *asset_root;
    int argc;
    char **argv;
};
struct TcpJob {
    pid_t pid;
    int stream, control, ready;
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
        {"--max-output-bytes", &g->output, TCP_BYTE_LIMIT, 0},
        {"--connections", &g->connections, TCP_CONNECTIONS, 0}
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
    if (opts[count-1].seen && g->connections < g->workers) return 0;
    return opts[0].seen && opts[1].seen && (!g->port || g->port >= 1024) &&
           g->workers && g->ms && g->input && g->output;
}

static int64_t tcp_now(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t)) return -1;
    return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

/* Only the supervisor can send this one record. Both rights refer to
 * the same stream. The kernel fills the two holes at 0 and 1 atomically
 * with respect to this single-threaded child. Never pass a listener. */
union TcpRights { struct cmsghdr align; unsigned char data[CMSG_SPACE(2 * sizeof(int))]; };
static int tcp_assign(int channel, int stream) {
    char token = 'C';
    struct iovec one = {&token, 1};
    union TcpRights rights = {0};
    struct msghdr message = {.msg_iov = &one, .msg_iovlen = 1,
        .msg_control = rights.data, .msg_controllen = sizeof rights.data};
    struct cmsghdr *c = CMSG_FIRSTHDR(&message);
    int fds[2] = {stream, stream};
    c->cmsg_level = SOL_SOCKET;
    c->cmsg_type = SCM_RIGHTS;
    c->cmsg_len = CMSG_LEN(sizeof fds);
    memcpy(CMSG_DATA(c), fds, sizeof fds);
    return sendmsg(channel, &message, MSG_NOSIGNAL | MSG_DONTWAIT) == 1;
}

static void tcp_worker(int channel, int sink, pid_t owner, const struct TcpGrant *g) {
    if (prctl(PR_SET_PDEATHSIG, SIGKILL) || getppid() != owner ||
        dup2(sink, 2) < 0 || dup2(channel, 3) < 0 || dup2(channel, 1) < 0 ||
        close(0) || syscall(SYS_close_range, 4u, ~0u, 0) || !apx_worker_limits()) _exit(71);
    tcp_nonblocking = g->connections != 0;
    tcp_in_left = g->input;
    tcp_out_left = g->output;
    fuel_limit = 10000000;
    if (!sandbox() || write(1, "R", 1) != 1 || close(1)) _exit(71);
    char token = 0;
    struct iovec one = {&token, 1};
    union TcpRights rights = {0};
    struct msghdr message = {.msg_iov = &one, .msg_iovlen = 1,
        .msg_control = rights.data, .msg_controllen = sizeof rights.data};
    ssize_t n = recvmsg(3, &message, MSG_CMSG_CLOEXEC);
    if (close(3) || n != 1 || token != 'C' || (message.msg_flags & (MSG_CTRUNC | MSG_TRUNC))) _exit(71);
    struct cmsghdr *c = CMSG_FIRSTHDR(&message);
    int fds[2];
    if (!c || c->cmsg_level != SOL_SOCKET || c->cmsg_type != SCM_RIGHTS ||
        c->cmsg_len != CMSG_LEN(sizeof fds) || CMSG_NXTHDR(&message, c)) _exit(71);
    memcpy(fds, CMSG_DATA(c), sizeof fds);
    if (fds[0] != 0 || fds[1] != 1) _exit(71);
    _exit(app_run(g->argc, g->argv));
}

static int tcp_prepare(struct TcpJob *j, int sink, pid_t owner, const struct TcpGrant *g) {
    int pair[2];
    if (socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0, pair)) return 0;
    pid_t pid = fork();
    if (!pid) tcp_worker(pair[1], sink, owner, g);
    close(pair[1]);
    if (pid < 0) { close(pair[0]); return 0; }
    *j = (struct TcpJob){.pid = pid, .stream = -1, .control = pair[0]};
    return 1;
}

static int tcp_ready(struct TcpJob *j) {
    char signal;
    if (recv(j->control, &signal, 1, MSG_DONTWAIT) != 1 || signal != 'R') return 0;
    j->ready = 1;
    return 1;
}

static void tcp_finish(struct TcpJob *job) {
    if (job->stream < 0) { close(job->control); job->pid = 0; return; }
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
        struct pollfd waiters[TCP_SLOTS + 2] = {{sigfd, POLLIN, 0}, {listener, POLLIN, 0}};
        unsigned n = 2;
        struct TcpJob *starting[TCP_SLOTS];
        for (unsigned i = 0; i < g->workers; i++) {
            struct TcpJob *j = &jobs[i];
            pid_t done = waitpid(j->pid, NULL, WNOHANG);
            if (done == j->pid) {
                if (!j->ready) { tcp_finish(j); return 71; }
                tcp_finish(j);
            } else if (done < 0 && errno != EINTR) {
                if (errno == ECHILD) tcp_finish(j);
                return 71;
            } else if (j->stream >= 0 && j->deadline <= now) tcp_reap(j);
            if (!j->pid && !tcp_prepare(j, sink, owner, g)) return 71;
            if (!j->ready) {
                starting[n-2] = j;
                waiters[n++] = (struct pollfd){j->control, POLLIN, 0};
            } else if (j->stream < 0) slot = j;
            else if (timeout < 0 || j->deadline - now < timeout) timeout = (int)(j->deadline - now);
        }
        if (!slot) waiters[1].fd = -1;
        int ready = poll(waiters, n, timeout);
        if (ready < 0 && errno == EINTR) continue;
        if (ready < 0) return 71;
        if (!ready) continue;
        if (waiters[0].revents) {
            struct signalfd_siginfo sig;
            if (read(sigfd, &sig, sizeof sig) != (ssize_t)sizeof sig) return 71;
            if (sig.ssi_signo == SIGINT || sig.ssi_signo == SIGTERM) return 0;
            continue;
        }
        for (unsigned i = 2; i < n; i++)
            if (waiters[i].revents && !tcp_ready(starting[i-2])) return 71;
        if (!slot || !waiters[1].revents) continue;
        if (!(waiters[1].revents & POLLIN)) return 71;
        int client = accept4(listener, NULL, NULL, SOCK_CLOEXEC);
        if (client < 0) {
            if (errno == EAGAIN || errno == ECONNABORTED || errno == EINTR) continue;
            return 71;
        }
        now = tcp_now();
        if (now < 0) { close(client); return 71; }
        if (!tcp_assign(slot->control, client)) {
            tcp_reap(slot);
            if (!tcp_prepare(slot, sink, owner, g)) { close(client); return 71; }
            close(client);
            continue;
        }
        close(slot->control);
        slot->control = -1;
        slot->stream = client;
        slot->deadline = now + g->ms;
    }
}

/* Optional client-first admission. A silent socket has a deadline and
 * occupies a table entry, but no process. Once assigned, a peer keeps
 * its isolated child and all budgets until EOF or the original deadline. */
struct TcpPeer { int fd; int64_t deadline; };
static int tcp_events(int listener, int sigfd, int sink, const struct TcpGrant *g,
                      struct TcpJob *jobs, struct TcpPeer *peers) {
    const pid_t owner=getpid();
    unsigned cursor=0;
    for (;;) {
        int64_t now=tcp_now();
        if (now<0) return 71;
        int64_t deadline=INT64_MAX;
        unsigned busy=0, warm=0, used=0;
        struct TcpJob *ready[TCP_SLOTS], *starting[TCP_SLOTS], *free_jobs[TCP_CONNECTIONS];
        unsigned nready=0, nfree=0;
        struct pollfd events[2+TCP_SLOTS+TCP_CONNECTIONS]={{sigfd,POLLIN,0},{listener,POLLIN,0}};
        unsigned n=2;
        for (unsigned i=0;i<g->connections;i++) {
            struct TcpJob *j=&jobs[i];
            if (j->pid) {
                if (j->stream>=0 && j->deadline<=now) tcp_reap(j);
                else if (j->stream>=0 && j->deadline<deadline) deadline=j->deadline;
            }
            if (!j->pid) free_jobs[nfree++]=j;
            else if (j->stream>=0) busy++;
            else {
                warm++;
                if (j->ready) ready[nready++]=j;
                else {
                    starting[n-2]=j;
                    events[n++]=(struct pollfd){j->control,POLLIN,0};
                }
            }
        }
        while (warm<g->workers && nfree) {
            struct TcpJob *j=free_jobs[--nfree];
            if (!tcp_prepare(j,sink,owner,g)) return 71;
            starting[n-2]=j;
            events[n++]=(struct pollfd){j->control,POLLIN,0};
            warm++;
        }
        unsigned first_peer=n, free_peer=g->connections;
        struct TcpPeer *polling[TCP_CONNECTIONS];
        for (unsigned i=0;i<g->connections;i++) {
            unsigned index=(cursor+i)%g->connections;
            struct TcpPeer *p=&peers[index];
            if (p->fd>=0 && p->deadline<=now) { close(p->fd); p->fd=-1; }
            if (p->fd<0) { if (free_peer==g->connections) free_peer=index; continue; }
            ++used;
            if (p->deadline<deadline) deadline=p->deadline;
            if (nready) {
                polling[n-first_peer]=p;
                events[n++]=(struct pollfd){p->fd,POLLIN,0};
            }
        }
        if (busy+used>=g->connections) events[1].fd=-1;
        now=tcp_now();
        if (now<0) return 71;
        int timeout=deadline==INT64_MAX ? -1 : deadline<=now ? 0 : (int)(deadline-now);
        int rc=poll(events,n,timeout);
        if (rc<0 && errno==EINTR) continue;
        if (rc<0) return 71;
        if (!rc) continue;
        if (events[0].revents) {
            struct signalfd_siginfo sig;
            if (read(sigfd,&sig,sizeof sig)!=(ssize_t)sizeof sig) return 71;
            if (sig.ssi_signo==SIGINT || sig.ssi_signo==SIGTERM) return 0;
            /* SIGCHLD coalesces. Drain every exited child exactly once. */
            for (;;) {
                pid_t pid=waitpid(-1,NULL,WNOHANG);
                if (pid<0 && errno==EINTR) continue;
                if (pid<=0) break;
                for (unsigned i=0;i<g->connections;i++) {
                    struct TcpJob *j=&jobs[i];
                    if (j->pid!=pid) continue;
                    tcp_finish(j);
                    if (!j->ready) return 71;
                    break;
                }
            }
            continue;
        }
        for (unsigned i=2;i<first_peer;i++)
            if (events[i].revents && !tcp_ready(starting[i-2])) return 71;
        for (unsigned i=first_peer;i<n && nready;i++) {
            if (!events[i].revents) continue;
            struct TcpPeer *p=polling[i-first_peer];
            now=tcp_now();
            if (now<0) return 71;
            if (now>=p->deadline || (events[i].revents & (POLLERR|POLLNVAL))) {
                close(p->fd);p->fd=-1;continue;
            }
            struct TcpJob *j=ready[--nready];
            if (!tcp_assign(j->control,p->fd)) { tcp_reap(j); continue; }
            close(j->control);j->control=-1;
            j->stream=p->fd;j->deadline=p->deadline;p->fd=-1;
            cursor=((unsigned)(p-peers)+1)%g->connections;
        }
        if (events[1].revents & POLLIN) {
            int fd=accept4(listener,NULL,NULL,SOCK_CLOEXEC|SOCK_NONBLOCK);
            if (fd<0) {
                if (errno==EAGAIN || errno==ECONNABORTED || errno==EINTR) continue;
                return 71;
            }
            now=tcp_now();
            if (now<0 || free_peer>=g->connections) { close(fd);return 71; }
            peers[free_peer]=(struct TcpPeer){fd,now+g->ms};
        } else if (events[1].revents) return 71;
    }
}

static int tcp_main(int argc, char **argv) {
    struct TcpGrant g = {.workers = 4, .ms = 5000, .input = 1048576, .output = 1048576};
    if (!tcp_options(argc, argv, &g)) {
        fputs("Usage: SERVER --bind 127.0.0.1 --port 0|1024..65535 [--asset-root DIR] [--workers N] [--connections N] "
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
        bind(listener, (struct sockaddr *)&addr, sizeof addr) || listen(listener, (int)(g.connections ? g.connections : g.workers)) ||
        getsockname(listener, (struct sockaddr *)&addr, &len)) {
        perror("loopback listener");
        return 71;
    }
    struct TcpJob jobs[TCP_CONNECTIONS] = {{0}};
    struct TcpPeer peers[TCP_CONNECTIONS];
    for (unsigned i=0;i<g.connections;i++) peers[i].fd=-1;
    int code = 71;
    for (unsigned i = 0; i < g.workers; i++)
        if (!tcp_prepare(&jobs[i], sink, getpid(), &g)) goto stop;
    for (unsigned i = 0; i < g.workers; i++) {
        struct pollfd startup[] = {{jobs[i].control, POLLIN, 0}, {sigfd, POLLIN, 0}};
        if (poll(startup, 2, 3000) <= 0 || startup[1].revents || !tcp_ready(&jobs[i])) goto stop;
    }
    if (printf("{\"address\":\"127.0.0.1\",\"port\":%u}\n", (unsigned)ntohs(addr.sin_port)) < 0 ||
        fflush(stdout)) goto stop;
    code = g.connections ? tcp_events(listener,sigfd,sink,&g,jobs,peers) :
                           tcp_dispatch(listener,sigfd,sink,&g,jobs);
stop:
    close(listener);
    for (unsigned i=0;i<g.connections;i++) if (peers[i].fd>=0) close(peers[i].fd);
    for (unsigned i=0;i<(g.connections ? g.connections : g.workers);i++) tcp_reap(&jobs[i]);
    close(sigfd);
    close(sink);
    return code;
}
