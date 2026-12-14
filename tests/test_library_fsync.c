/* Linked only into the fault-test server. File sync and rename still happen;
 * simulate an I/O error precisely at the directory durability boundary. */
#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>

int __real_fsync(int fd);
int __wrap_fsync(int fd) {
    struct stat st;
    if (!fstat(fd, &st) && S_ISDIR(st.st_mode)) {
        errno = EIO;
        return -1;
    }
    return __real_fsync(fd);
}
