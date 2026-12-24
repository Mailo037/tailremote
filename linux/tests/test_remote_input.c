#include "util/tr_remote_input.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define CHECK(cond)                                                               \
    do {                                                                          \
        if (!(cond)) {                                                            \
            fprintf(stderr, "FAIL: %s:%d: %s\n", __FILE__, __LINE__, #cond);      \
            exit(1);                                                              \
        }                                                                         \
    } while (0)

int main(void) {
    char dir[] = "/tmp/tr-remote-input-XXXXXX";
    CHECK(mkdtemp(dir));
    CHECK(setenv("XDG_RUNTIME_DIR", dir, 1) == 0);

    CHECK(!tr_remote_input_recent());
    tr_remote_input_mark();
    CHECK(tr_remote_input_recent());
    usleep(700 * 1000);
    CHECK(!tr_remote_input_recent());
    tr_remote_input_mark();
    CHECK(tr_remote_input_recent());

    char path[128];
    snprintf(path, sizeof(path), "%s/tailremote-remote-input", dir);
    /* A torn or empty file must not lock the local user out. */
    CHECK(truncate(path, 3) == 0);
    CHECK(!tr_remote_input_recent());
    CHECK(unlink(path) == 0);
    CHECK(rmdir(dir) == 0);

    CHECK(unsetenv("XDG_RUNTIME_DIR") == 0);
    tr_remote_input_mark();
    CHECK(!tr_remote_input_recent());
    puts("PASS test_remote_input");
    return 0;
}
