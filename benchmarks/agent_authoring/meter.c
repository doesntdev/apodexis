/* Observe exactly one child, from within the same empty sandbox for each lane. */
#define _GNU_SOURCE
#include <stdio.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static long long now(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts)) _exit(120);
    return (long long)ts.tv_sec * 1000000000 + ts.tv_nsec;
}

int main(int argc, char **argv) {
    if (argc < 2) return 120;
    long long start = now();
    pid_t pid = fork();
    if (pid < 0) return 120;
    if (!pid) {
        execv(argv[1], argv + 1);
        _exit(121);
    }
    int status;
    struct rusage u;
    if (wait4(pid, &status, 0, &u) != pid) return 122;
    long long ns = now() - start;
    long long cpu = (u.ru_utime.tv_sec + u.ru_stime.tv_sec) * 1000000LL +
                    u.ru_utime.tv_usec + u.ru_stime.tv_usec;
    if (!WIFEXITED(status) || WEXITSTATUS(status)) return 123;
    fprintf(stderr, "{\"ns\":%lld,\"cpu_us\":%lld,\"peak_kib\":%ld,\"exit\":0}\n",ns,cpu,u.ru_maxrss);
    return 0;
}
