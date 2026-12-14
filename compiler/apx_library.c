/* Local, operator-selected library. The directory inode, not the replaceable
 * catalog inode, serializes publication across independent MCP processes. */
#define _GNU_SOURCE
#include "apx_library.h"
#include "apx_hash.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/openat2.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

#define MAGIC "APXL1 "
#define HEADER (sizeof(MAGIC) - 1 + 64 + 1)
#define CATALOG "catalog"
#define PENDING ".apxl-pending"
static const char corrupt[] = "corrupt_library", io[] = "storage_error", quota[] = "quota_exceeded";

static int digest_name(const char *s) {
    return s && strlen(s) == 64 && strspn(s, "0123456789abcdef") == 64;
}
static int directory_ok(int fd) {
    struct stat st;
    return !fstat(fd, &st) && S_ISDIR(st.st_mode) && st.st_uid == geteuid() &&
           (st.st_mode & 07777) == 0700;
}
static int regular(const struct stat *st, size_t max) {
    return S_ISREG(st->st_mode) && st->st_uid == geteuid() && st->st_nlink == 1 &&
           (st->st_mode & 07777) == 0600 && st->st_size >= 0 && (uint64_t)st->st_size <= max;
}
static char *read_object(int dir, const char *name, size_t max) {
    int fd = openat(dir, name, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0)
        return NULL;
    struct stat st;
    char *s = NULL;
    if (fstat(fd, &st) || !regular(&st, max))
        goto out;
    size_t n = (size_t)st.st_size, at = 0;
    s = malloc(n + 1);
    if (!s)
        goto out;
    while (at < n) {
        ssize_t got = read(fd, s + at, n - at);
        if (got < 0 && errno == EINTR)
            continue;
        if (got <= 0)
            break;
        at += (size_t)got;
    }
    if (at != n || read(fd, s + n, 1) != 0 || memchr(s, 0, n)) {
        free(s);
        s = NULL;
    } else
        s[n] = 0;
out:
    close(fd);
    return s;
}
char *apx_library_source(int fd, const char *digest) {
    if (!digest_name(digest))
        return NULL;
    char *s = read_object(fd, digest, APX_LIB_SOURCE), actual[65];
    if (!s)
        return NULL;
    apx_sha256(s, strlen(s), actual);
    if (strcmp(actual, digest)) {
        free(s);
        return NULL;
    }
    return s;
}

/* An exclusive lock owns the single scratch name. Only the catalog rename
 * makes a revision visible. A lost reply after rename is safe to replay. */
static const char *replace(int dir, const char *name, const char *data, size_t n) {
    int fd = openat(dir, PENDING, O_CREAT | O_EXCL | O_CLOEXEC | O_WRONLY | O_NOFOLLOW, 0600);
    if (fd < 0)
        return io;
    size_t at = 0;
    while (at < n) {
        ssize_t w = write(fd, data + at, n - at);
        if (w < 0 && errno == EINTR)
            continue;
        if (w <= 0)
            break;
        at += (size_t)w;
    }
    int failed = at != n || fchmod(fd, 0600) || fsync(fd);
    if (close(fd) || failed || renameat(dir, PENDING, dir, name)) {
        unlinkat(dir, PENDING, 0);
        return io;
    }
    return fsync(dir) ? "commit_uncertain" : NULL;
}
static const char *commit_catalog(int fd, const char *json) {
    char hash[65];
    size_t n = strlen(json);
    apx_sha256(json, n, hash);
    char *s = malloc(HEADER + n + 1);
    if (!s)
        return io;
    memcpy(s, MAGIC, sizeof(MAGIC) - 1);
    memcpy(s + sizeof(MAGIC) - 1, hash, 64);
    s[HEADER - 1] = '\n';
    memcpy(s + HEADER, json, n + 1);
    const char *error = replace(fd, CATALOG, s, HEADER + n);
    free(s);
    return error;
}

/* Do not accept an unrelated directory or reconstruct a lost catalog by
 * scanning blobs. Count even unreachable blobs from interrupted writers. */
static const char *inventory(int dir, ApxLibrary *lib, int init) {
    int scan = openat(dir, ".", O_RDONLY | O_CLOEXEC | O_DIRECTORY);
    if (scan < 0)
        return io;
    DIR *d = fdopendir(scan);
    if (!d) {
        close(scan);
        return io;
    }
    int catalog = 0, pending = 0;
    const char *error = NULL;
    for (;;) {
        errno = 0;
        struct dirent *entry = readdir(d);
        if (!entry) {
            if (errno)
                error = io;
            break;
        }
        const char *name = entry->d_name;
        if (!strcmp(name, ".") || !strcmp(name, ".."))
            continue;
        struct stat st;
        if (fstatat(dir, name, &st, AT_SYMLINK_NOFOLLOW) || !regular(&st, APX_LIB_CATALOG + HEADER)) {
            error = corrupt;
            break;
        }
        if (!strcmp(name, CATALOG))
            catalog = 1;
        else if (!strcmp(name, PENDING))
            pending = 1;
        else if (digest_name(name) && regular(&st, APX_LIB_SOURCE)) {
            lib->used += (size_t)st.st_size;
            if (++lib->objects > APX_LIB_OBJECTS || lib->used > APX_LIB_BLOBS) {
                error = quota;
                break;
            }
        } else {
            error = corrupt;
            break;
        }
    }
    closedir(d);
    if (error)
        return error;
    if (!catalog) {
        if (!init || lib->objects || pending)
            return corrupt;
        return commit_catalog(dir, "[]");
    }
    return NULL;
}
void apx_library_end(int fd, ApxLibrary *lib) {
    free(lib->bytes);
    lib->bytes = NULL;
    flock(fd, LOCK_UN);
}
static const char *load(int fd, ApxLibrary *lib, int exclusive, int init) {
    *lib = (ApxLibrary){.exclusive = exclusive};
    if (flock(fd, exclusive ? LOCK_EX : LOCK_SH))
        return io;
    const char *error = directory_ok(fd) ? inventory(fd, lib, init) : corrupt;
    if (error)
        goto failed;
    error = corrupt;
    char *s = lib->bytes = read_object(fd, CATALOG, APX_LIB_CATALOG + HEADER);
    if (!s || strlen(s) < HEADER + 2 || memcmp(s, MAGIC, sizeof(MAGIC) - 1) || s[HEADER - 1] != '\n')
        goto failed;
    char *body = s + HEADER;
    size_t n = strlen(body);
    apx_sha256(body, n, lib->revision);
    if (memcmp(s + sizeof(MAGIC) - 1, lib->revision, 64) || *body != '[' || body[n - 1] != ']')
        goto failed;
    lib->rows = apx_json_parse(body, n);
    if (apx_json_kind(lib->rows) != 5 || apx_json_length(lib->rows) > APX_LIB_ROWS)
        goto failed;
    return NULL;
failed:
    apx_library_end(fd, lib);
    return error;
}
int apx_library_open(const char *path) {
    if (!path || path[0] != '/' || !path[1])
        return -1;
    struct open_how how = {.flags = O_RDONLY | O_CLOEXEC | O_DIRECTORY, .resolve = RESOLVE_NO_SYMLINKS};
    int fd = (int)syscall(SYS_openat2, AT_FDCWD, path, &how, sizeof how);
    if (fd < 0)
        return -1;
    ApxLibrary lib;
    if (load(fd, &lib, 1, 1)) {
        close(fd);
        return -1;
    }
    apx_library_end(fd, &lib);
    return fd;
}
const char *apx_library_load(int fd, ApxLibrary *lib, int exclusive) {
    return load(fd, lib, exclusive, 0);
}
const char *apx_library_publish(int fd, const ApxLibrary *lib, const char *source, const char *row) {
    if (!lib->exclusive || !lib->bytes || !directory_ok(fd))
        return io;
    const char *body = lib->bytes + HEADER;
    size_t n = strlen(body), m = strlen(row), bytes = strlen(source);
    if (bytes > APX_LIB_SOURCE || apx_json_length(lib->rows) >= APX_LIB_ROWS ||
        m + 1 > APX_LIB_CATALOG - n)
        return quota;
    char key[65];
    apx_sha256(source, bytes, key);
    struct stat st;
    /* The exclusive lock, validated catalog and accepted new row establish
     * that an old pending file belongs to an interrupted publication. Never
     * consume it during discovery or while the committed state is unknown. */
    if (!fstatat(fd, PENDING, &st, AT_SYMLINK_NOFOLLOW)) {
        if (!regular(&st, APX_LIB_CATALOG + HEADER))
            return corrupt;
        if (unlinkat(fd, PENDING, 0))
            return io;
    } else if (errno != ENOENT)
        return io;
    if (fstatat(fd, key, &st, AT_SYMLINK_NOFOLLOW)) {
        if (errno != ENOENT)
            return io;
        if (lib->objects >= APX_LIB_OBJECTS || bytes > APX_LIB_BLOBS - lib->used)
            return quota;
        const char *error = replace(fd, key, source, bytes);
        if (error)
            return error;
    }
    char *check = apx_library_source(fd, key);
    int exact = check && !strcmp(check, source);
    free(check);
    if (!exact)
        return corrupt;
    char *json = malloc(n + m + 2);
    if (!json)
        return io;
    memcpy(json, body, n - 1);
    size_t at = n - 1;
    if (apx_json_length(lib->rows))
        json[at++] = ',';
    memcpy(json + at, row, m);
    json[at + m] = ']';
    json[at + m + 1] = 0;
    const char *error = commit_catalog(fd, json);
    free(json);
    return error;
}
