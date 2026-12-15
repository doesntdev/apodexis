/* Only `build --cli` defines this absolute symbol. Neither argv nor a saved
 * MCP program can switch the ABI of an existing worker image. */
extern const char apx_cli_profile __attribute__((weak));
static int app_run(int argc, char **argv) {
    console_active = 1;
    if (setjmp(escape)) {
        fprintf(stderr, "%s: ", error_code);
        fwrite(error_message, 1, error_message_length, stderr);
        fputc('\n', stderr);
        reset_memory();
        return 70;
    }
    ApxValue *args = apx_array_new(argc);
    for (int i = 0; i < argc; i++) {
        size_t n = strlen(argv[i]);
        if (!valid_utf8((unsigned char *)argv[i], n))
            apx_trap("argv must be UTF-8");
        args->items[i] = apx_string(argv[i], n);
    }
    int64_t status = integer(apx_entry(args));
    if (status < 0 || status > 255)
        apx_trap("CLI status outside 0..255");
    reset_memory();
    return console_failed && !status ? 74 : (int)status;
}
static int app_execute(int argc, char **argv) {
    if (syscall(SYS_close_range, 3u, ~0u, 0))
        return 71;
#ifdef APX_TCP_SERVER
    if (!apx_worker_limits()) return 71;
    fuel_limit = 10000000;
#else
    apx_local_resources();
    fuel_limit = UINT64_MAX;
#endif
    if (!sandbox()) {
        fputs("cannot install native restrictions\n", stderr);
        return 70;
    }
    return app_run(argc, argv);
}
/* Publish the anonymous inode only on success. Never replace user data;
 * the application gets no descriptor for the output directory. */
static int app_file_output(const char *path, int n, char **args) {
    const char *slash = strrchr(path, '/');
    const char *leaf = slash ? slash + 1 : path;
    if (!*leaf)
        return 73;
    char *dir = slash ? strndup(path, slash == path ? 1 : (size_t)(slash - path)) : strdup(".");
    if (!dir)
        return 71;
    int parent = open(dir, O_DIRECTORY | O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
    free(dir);
    if (parent < 0)
        return 73;
    struct stat st;
    if (fstatat(parent, leaf, &st, AT_SYMLINK_NOFOLLOW) == 0 || errno != ENOENT) {
        close(parent);
        return 73;
    }
    int fd = openat(parent, ".", O_TMPFILE | O_RDWR | O_CLOEXEC, 0600);
    if (fd < 0) {
        close(parent);
        return 73;
    }
    pid_t owner = getpid(), pid = fork();
    if (pid == 0) {
        if (prctl(PR_SET_PDEATHSIG, SIGKILL) || owner != getppid() || dup2(fd, 1) < 0)
            _exit(71);
        close(fd);
        close(parent);
        int code = app_execute(n, args);
        fflush(stderr);
        _exit(code);
    }
    int status = 0, rc = 71;
    if (pid > 0) {
        pid_t w;
        do
            w = waitpid(pid, &status, 0);
        while (w < 0 && errno == EINTR);
        if (w == pid)
            rc = WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
        if (!rc) {
            if (fsync(fd))
                rc = 74;
            else if (linkat(fd, "", parent, leaf, AT_EMPTY_PATH)) {
                /* AT_EMPTY_PATH is not available to every unprivileged user. */
                char ref[64];
                snprintf(ref, sizeof ref, "/proc/self/fd/%d", fd);
                if (linkat(AT_FDCWD, ref, parent, leaf, AT_SYMLINK_FOLLOW))
                    rc = 73;
            }
        }
    }
    close(fd);
    close(parent);
    return rc;
}
static int app_main(int argc, char **argv) {
    /* Never let a missing standard descriptor alias a private file or
     * directory descriptor. Unbound channels are connected to /dev/null. */
    for (int channel = 0; channel < 3; channel++) {
        if (fcntl(channel, F_GETFD) == -1) {
            if (errno != EBADF || open("/dev/null", channel ? O_WRONLY : O_RDONLY) != channel)
                return 71;
        }
    }
    const char *input = NULL, *output = NULL;
    int n = 0, options = 1;
    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        if (options && !strcmp(arg, "--")) {
            options = 0;
            continue;
        }
        if (options && (!strcmp(arg, "--input") || !strcmp(arg, "--output"))) {
            const char **slot = !strcmp(arg, "--input") ? &input : &output;
            if (*slot || i + 1 == argc) {
                fputs("missing or duplicate --input/--output\n", stderr);
                return 64;
            }
            *slot = argv[++i];
            continue;
        }
        argv[n++] = argv[i];
    }
    struct rlimit no_core = {0, 0};
    if (setrlimit(RLIMIT_CORE, &no_core))
        return 71;
    if (input && strcmp(input, "-")) {
        int fd = open(input, O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK | O_NOCTTY);
        struct stat st;
        if (fd < 0 || fstat(fd, &st) || !S_ISREG(st.st_mode) || dup2(fd, 0) < 0) {
            fputs("cannot read regular input file\n", stderr);
            if (fd >= 0)
                close(fd);
            return 66;
        }
        if (fd != 0)
            close(fd);
    }
    if (output && strcmp(output, "-")) {
        int rc = app_file_output(output, n, argv);
        if (rc == 73)
            fputs("cannot create output (use a new path on a filesystem with O_TMPFILE support)\n",
                  stderr);
        return rc;
    }
    return app_execute(n, argv);
}
