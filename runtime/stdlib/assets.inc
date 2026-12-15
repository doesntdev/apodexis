/* Optional immutable asset grant. Only the TCP supervisor runs the loader,
 * before it accepts traffic. No request path is ever opened by a worker. */
#include <dirent.h>
#include <linux/openat2.h>

enum { ASSET_COUNT = 256, ASSET_FILE = 524288, ASSET_TOTAL = 8388608, ASSET_KEY = 512 };
struct Asset {
    char key[ASSET_KEY];
    unsigned char *bytes;
    size_t length;
};
static struct Asset assets[ASSET_COUNT];
static size_t asset_count, asset_total, asset_entries;
static int assets_granted;

static int asset_name(const char *s) {
    if (!*s || *s == '.') return 0;
    for (; *s; ++s)
        if (!((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') ||
              (*s >= '0' && *s <= '9') || *s == '.' || *s == '-' || *s == '_')) return 0;
    return 1;
}

static int asset_file(int pinned, const char *key, const struct stat *st) {
    if (st->st_nlink != 1 || st->st_size < 0 || st->st_size > ASSET_FILE ||
        (size_t)st->st_size > ASSET_TOTAL - asset_total) return 0;
    /* Reopen the exact pinned inode only after checking its type. Do not
     * open devices or block on a FIFO even if a directory entry is swapped. */
    char path[64];
    snprintf(path, sizeof path, "/proc/self/fd/%d", pinned);
    int fd = open(path, O_RDONLY | O_CLOEXEC | O_NONBLOCK | O_NOCTTY);
    if (fd < 0) return 0;
    size_t n = (size_t)st->st_size, at = 0;
    unsigned char *bytes = malloc(n + 1);
    struct stat after;
    int ok = 0;
    while (bytes && at <= n) {
        ssize_t got = read(fd, bytes + at, n + 1 - at);
        if (got < 0 && errno == EINTR) continue;
        if (got <= 0) {
            ok = !got && at == n && !fstat(fd, &after) && after.st_dev == st->st_dev &&
                 after.st_ino == st->st_ino && after.st_nlink == 1 && after.st_size == st->st_size &&
                 after.st_ctim.tv_sec == st->st_ctim.tv_sec && after.st_ctim.tv_nsec == st->st_ctim.tv_nsec;
            break;
        }
        at += (size_t)got;
    }
    close(fd);
    if (!ok) { free(bytes); return 0; }
    struct Asset *entry = &assets[asset_count++];
    memcpy(entry->key, key, strlen(key) + 1);
    entry->bytes = bytes;
    entry->length = n;
    asset_total += n;
    return 1;
}

static int asset_walk(int root, int fd, const char *prefix, unsigned depth) {
    DIR *dir = fdopendir(fd);
    if (!dir) { close(fd); return 0; }
    int ok = 0;
    for (;;) {
        errno = 0;
        struct dirent *item = readdir(dir);
        if (!item) { ok = !errno; break; }
        const char *name = item->d_name;
        if (!strcmp(name, ".") || !strcmp(name, "..")) continue;
        if (++asset_entries > ASSET_COUNT || !asset_name(name)) break;
        char key[ASSET_KEY];
        int n = snprintf(key, sizeof key, "%s%s%s", prefix, *prefix ? "/" : "", name);
        if (n < 1 || (size_t)n >= sizeof key) break;
        /* Resolve every full key from the pinned root, not from the last
         * directory visited. Refuse mount crossings and every symlink. */
        struct open_how how = {.flags = O_PATH | O_CLOEXEC,
            .resolve = RESOLVE_BENEATH | RESOLVE_NO_SYMLINKS | RESOLVE_NO_XDEV};
        int pinned = syscall(SYS_openat2, root, key, &how, sizeof how);
        if (pinned < 0) break;
        struct stat st;
        int loaded = 0;
        if (!fstat(pinned, &st)) {
            if (S_ISREG(st.st_mode)) loaded = asset_file(pinned, key, &st);
            else if (S_ISDIR(st.st_mode) && depth < 8) {
                int next = openat(pinned, ".", O_RDONLY | O_CLOEXEC | O_DIRECTORY);
                if (next >= 0) loaded = asset_walk(root, next, key, depth + 1);
            }
        }
        close(pinned);
        if (!loaded) break;
    }
    closedir(dir);
    return ok;
}

static int asset_load(const char *path) {
    struct open_how how = {.flags = O_PATH | O_CLOEXEC | O_DIRECTORY, .resolve = RESOLVE_NO_SYMLINKS};
    int root = syscall(SYS_openat2, AT_FDCWD, path, &how, sizeof how);
    if (root < 0) return 0;
    int fd = openat(root, ".", O_RDONLY | O_CLOEXEC | O_DIRECTORY);
    assets_granted = fd >= 0 && asset_walk(root, fd, "", 0);
    close(root);
    return assets_granted;
}

static ApxValue *asset_read(ApxValue *key) {
    if (!assets_granted) return host_error("capability_denied");
    require_kind(key, VSTR);
    if (key->length < ASSET_KEY) {
        for (size_t i = 0; i < asset_count; ++i) {
            const struct Asset *a = &assets[i];
            if (strlen(a->key) == key->length && !memcmp(a->key, key->text, key->length)) {
                apx_charge((int64_t)(a->length / 32 + 1));
                return binary_ok(binary_bytes(a->bytes, a->length));
            }
        }
    }
    return host_error("asset_not_found");
}
