#define _GNU_SOURCE
#include "../compiler/apx_library.h"
#include "../compiler/apx_hash.h"
#include <assert.h>
#include <fcntl.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

/* Terminate a real writer on either side of catalog replacement. */
static int interrupt_at;
int __real_renameat(int, const char *, int, const char *);
int __wrap_renameat(int a, const char *src, int b, const char *dst) {
    if (!strcmp(dst, "catalog") && interrupt_at == 1)
        _exit(51);
    int rc = __real_renameat(a, src, b, dst);
    if (!rc && !strcmp(dst, "catalog") && interrupt_at == 2)
        _exit(52);
    return rc;
}
int main(void) {
    char dir[4096], digest[65];
    assert(getcwd(dir, sizeof dir) && strlen(dir) < 4000);
    strcat(dir, "/.build/lib-store-XXXXXX");
    assert(mkdtemp(dir));
    assert(apx_library_open(".") == -1);
    assert(!chmod(dir, 0755) && apx_library_open(dir) == -1 && !chmod(dir, 0700));
    int fd = apx_library_open(dir);
    assert(fd >= 0 && (fcntl(fd, F_GETFD) & FD_CLOEXEC));
    ApxLibrary lib;
    const char *source = "M sample\n";
    apx_sha256(source, strlen(source), digest);
    for (int mode = 1; mode <= 2; mode++) {
        pid_t child = fork();
        assert(child >= 0);
        if (!child) {
            close(fd);
            fd = apx_library_open(dir);
            assert(fd >= 0 && !apx_library_load(fd, &lib, 1));
            interrupt_at = mode;
            apx_library_publish(fd, &lib, source, "{\"v\":1}");
            _exit(99);
        }
        int status;
        assert(waitpid(child, &status, 0) == child && WIFEXITED(status) &&
               WEXITSTATUS(status) == 50 + mode);
        close(fd);
        fd = apx_library_open(dir);
        assert(fd >= 0 && !apx_library_load(fd, &lib, 0));
        assert(apx_json_length(lib.rows) == (size_t)(mode - 1));
        /* Opening and reading must leave the interrupted stage alone. The
         * next verified publication can reclaim the old temporary name. */
        assert((faccessat(fd, ".apxl-pending", F_OK, 0) == 0) == (mode == 1));
        apx_library_end(fd, &lib);
    }
    char *text = apx_library_source(fd, digest);
    assert(text && !strcmp(text, source));
    free(text);
    assert(!apx_library_load(fd, &lib, 1));
    char *huge = calloc(APX_LIB_CATALOG + 2, 1);
    assert(huge);
    memset(huge, 'a', APX_LIB_CATALOG + 1);
    assert(apx_library_publish(fd, &lib, source, huge));
    free(huge);
    apx_library_end(fd, &lib);
    assert(!linkat(fd, digest, fd, "other", 0) && !apx_library_source(fd, digest));
    assert(!unlinkat(fd, "other", 0));
    int corrupt = openat(fd, digest, O_WRONLY);
    assert(corrupt >= 0);
    assert(write(corrupt, "N", 1) == 1);
    close(corrupt);
    assert(!apx_library_source(fd, digest));
    assert(!unlinkat(fd, digest, 0) && !symlinkat("catalog", fd, digest));
    assert(!apx_library_source(fd, digest) && apx_library_open(dir) == -1);
    assert(!unlinkat(fd, digest, 0) && !mkfifoat(fd, digest, 0600));
    assert(!apx_library_source(fd, digest) && apx_library_open(dir) == -1);
    assert(!unlinkat(fd, digest, 0));
    corrupt = openat(fd, "catalog", O_WRONLY);
    assert(corrupt >= 0);
    assert(write(corrupt, "!", 1) == 1);
    close(corrupt);
    int stage = openat(fd, ".apxl-pending", O_CREAT | O_EXCL | O_WRONLY, 0600);
    assert(stage >= 0 && write(stage, "pending", 7) == 7 && !close(stage));
    assert(apx_library_open(dir) == -1);
    struct stat st;
    assert(!fstatat(fd, ".apxl-pending", &st, AT_SYMLINK_NOFOLLOW) && st.st_size == 7);
    assert(!unlinkat(fd, ".apxl-pending", 0));
    assert(!unlinkat(fd, "catalog", 0));
    int orphan = openat(fd, digest, O_CREAT | O_EXCL | O_WRONLY, 0600);
    assert(orphan >= 0);
    close(orphan);
    assert(apx_library_open(dir) == -1);
    assert(!unlinkat(fd, digest, 0));
    close(fd);
    assert(!rmdir(dir));
    apx_json_reset();
    puts("library store: atomic crash recovery, quotas and unsafe objects PASS");
}
