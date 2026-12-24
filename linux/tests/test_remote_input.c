#include "util/tr_remote_input.h"

#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define CHECK(cond)                                                               \
    do {                                                                          \
        if (!(cond)) {                                                            \
            fprintf(stderr, "FAIL: %s:%d: %s\n", __FILE__, __LINE__, #cond);      \
            exit(1);                                                              \
        }                                                                         \
    } while (0)

static uint64_t now_ms(void) {
    struct timespec ts;
    CHECK(clock_gettime(CLOCK_MONOTONIC, &ts) == 0);
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

/* Reads the note the way the Hub does, see mark_in() in hub/src-tauri/src/linux.rs. */
static uint64_t read_mark(const char *path) {
    uint64_t mark = 0;
    struct stat st;
    CHECK(lstat(path, &st) == 0 && S_ISREG(st.st_mode));
    CHECK((st.st_mode & 0777) == 0600 && st.st_size == (off_t)sizeof(mark));
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    CHECK(fd >= 0);
    CHECK(read(fd, &mark, sizeof(mark)) == (ssize_t)sizeof(mark));
    close(fd);
    return mark;
}

int main(void) {
    umask(022);
    char dir[] = "/tmp/tr-remote-input-XXXXXX";
    CHECK(mkdtemp(dir));
    CHECK(setenv("XDG_RUNTIME_DIR", dir, 1) == 0);

    char path[128];
    snprintf(path, sizeof(path), "%s/tailremote-remote-input", dir);
    for (int i = 0; i < 2; ++i) {
        const uint64_t before = now_ms();
        tr_remote_input_mark();
        const uint64_t mark = read_mark(path);
        CHECK(mark >= before && mark <= now_ms());
        usleep(20 * 1000);
    }
    /* A torn file is repaired by the next press. */
    CHECK(truncate(path, 3) == 0);
    tr_remote_input_mark();
    CHECK(read_mark(path) != 0);
    /* Another user's link must not redirect the note. */
    CHECK(unlink(path) == 0);
    CHECK(symlink("elsewhere", path) == 0);
    tr_remote_input_mark();
    char target[160];
    snprintf(target, sizeof(target), "%s/elsewhere", dir);
    CHECK(access(target, F_OK) != 0);
    CHECK(unlink(path) == 0);
    CHECK(rmdir(dir) == 0);

    CHECK(unsetenv("XDG_RUNTIME_DIR") == 0);
    tr_remote_input_mark();
    puts("PASS test_remote_input");
    return 0;
}
