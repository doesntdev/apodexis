/* CLI-only data profiles are isolated from all v1-v3 grants. Grant one of a
 * chunk directory or an operator-owned SQLite binding, never both. */
static const char *data_policy(ApxHostPolicy *p, ApxValue *obj) {
    if (p->serving)
        return "data profiles require CLI run";
    for (size_t i = 0; i < apx_json_length(obj); i++) {
        const char *k = apx_json_key(obj, i);
        if (!k || strlen(k) != apx_json_key_length(obj, i) ||
            (strcmp(k, "schema") && strcmp(k, "max_bytes") && strcmp(k, "max_requests") &&
             strcmp(k, "sqlite") && strcmp(k, "chunk_root")))
            return "unknown data policy field";
    }
    ApxValue *root = apx_json_get(obj, "chunk_root"), *db = apx_json_get(obj, "sqlite"),
             *n = apx_json_get(obj, "max_bytes");
    uint64_t x;
    if (!!root == !!db)
        return "select one data capability";
    if (n) {
        if (!apx_json_unsigned(n, &x) || !x || x > HOST_BYTES)
            return "invalid host max_bytes";
        p->max_bytes = (size_t)x;
    }
    n = apx_json_get(obj, "max_requests");
    if (n) {
        if (!apx_json_unsigned(n, &x) || !x || x > 1024)
            return "invalid host max_requests";
        p->max_requests = (unsigned)x;
    }
    if (root) {
        const char *path = string(root);
        if (!path || path[0] != '/' || !path[1])
            return "expected absolute data directory";
        struct open_how how = {.flags = O_RDONLY | O_CLOEXEC | O_DIRECTORY,
                               .resolve = RESOLVE_NO_SYMLINKS};
        p->chunk_root = (int)syscall(SYS_openat2, AT_FDCWD, path, &how, sizeof how);
        struct stat st, slash;
        if (p->chunk_root < 0 || fstat(p->chunk_root, &st) || stat("/", &slash) ||
            (st.st_dev == slash.st_dev && st.st_ino == slash.st_ino))
            return "invalid chunk directory";
        return NULL;
    }
#ifdef APX_SQLITE
    p->db = db_load(db);
    return p->db ? NULL : "invalid SQLite grant";
#else
    return "SQLite support not installed";
#endif
}

/* Return a valid prefix ending at a UTF-8 scalar boundary, never mask invalid
 * input at EOF or consume bytes the caller has not received. */
static size_t complete_prefix(const char *s, size_t n) {
    if (!n)
        return 0;
    size_t start = n - 1;
    while (start && ((unsigned char)s[start] & 0xc0) == 0x80 && n - start < 4)
        start--;
    unsigned char lead = (unsigned char)s[start];
    size_t width = lead >= 0xc2 && lead <= 0xdf   ? 2
                   : lead >= 0xe0 && lead <= 0xef ? 3
                   : lead >= 0xf0 && lead <= 0xf4 ? 4
                                                  : 1;
    return width > n - start ? start : n;
}
static char *read_chunk(ApxHostPolicy *p, const char *request) {
    if (p->chunk_root < 0)
        return failure("capability_denied");
    if (strlen(request) > 8192)
        return failure("invalid_chunk_request");
    ApxValue *v = apx_json_parse(request, strlen(request));
    const char *path = string(apx_json_get(v, "path"));
    uint64_t pos, bytes;
    if (apx_json_kind(v) != 6 || apx_json_length(v) != 3 || !path ||
        !apx_json_unsigned(apx_json_get(v, "offset"), &pos) || pos > INT64_MAX ||
        !apx_json_unsigned(apx_json_get(v, "bytes"), &bytes) || !bytes)
        return failure("invalid_chunk_request");
    if (bytes > p->max_bytes)
        return failure("host_byte_limit");
    char name[NAME_MAX + 1];
    int dir = parent_dir(p->chunk_root, path, name);
    if (dir < 0)
        return failure("filesystem_read_denied");
    int fd = openat(dir, name, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
    close(dir);
    struct stat st;
    if (fd < 0 || fstat(fd, &st) || !S_ISREG(st.st_mode) || st.st_nlink != 1 || st.st_size < 0 ||
        pos > (uint64_t)st.st_size) {
        if (fd >= 0)
            close(fd);
        return failure("filesystem_read_failed");
    }
    size_t length = (size_t)((uint64_t)st.st_size - pos);
    if (length > bytes)
        length = (size_t)bytes;
    char *buf = malloc(length + 1);
    if (!buf) {
        close(fd);
        return failure("host_storage_limit");
    }
    size_t n = 0;
    while (n < length) {
        ssize_t got = pread(fd, buf + n, length - n, (off_t)(pos + n));
        if (got < 0 && errno == EINTR)
            continue;
        if (got <= 0)
            break;
        n += (size_t)got;
    }
    close(fd);
    size_t used = pos + n < (uint64_t)st.st_size ? complete_prefix(buf, n) : n;
    char *reply = n != length                             ? failure("filesystem_read_failed")
                  : (n && !used) || !text_utf8(buf, used) ? failure("filesystem_non_utf8")
                                                          : success(apx_string(buf, (int64_t)used));
    free(buf);
    return reply;
}
