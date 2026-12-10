#ifndef TRAVA_SAIDA
#define TRAVA_SAIDA

#include <cstdio>
#include <cstring>
#include <cerrno>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

// Exclusive lock on the output file for the whole run. Without it, a second
// instance on the same file (a resume started while the old workers are still
// alive) truncates the file under the first one, which keeps writing at its own
// offset and leaves cut lines in the middle of the dataset. Take the lock
// before any truncate or fopen of the file. The descriptor is never closed, so
// the lock lasts until the process exits.
static inline bool travar_saida(const char* programa, const char* path) {
    const int fd = open(path, O_RDWR | O_CREAT, 0644);
    if (fd < 0) {
        fprintf(stderr, "%s: cannot open %s: %s\n", programa, path, strerror(errno));
        return false;
    }
    if (flock(fd, LOCK_EX | LOCK_NB) != 0) {
        if (errno == EWOULDBLOCK) {
            fprintf(stderr, "%s: %s is in use by another process "
                            "(an earlier run still alive? stop it before resuming)\n",
                    programa, path);
        } else {
            fprintf(stderr, "%s: cannot lock %s: %s\n", programa, path, strerror(errno));
        }
        close(fd);
        return false;
    }
    return true;
}

#endif
