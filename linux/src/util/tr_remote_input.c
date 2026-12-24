#include "util/tr_remote_input.h"

#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

/* Covers compositor and panel latency. Both users share one pointer, so a local click
 * this soon after a remote one is unlikely. */
#define TR_REMOTE_INPUT_WINDOW_MS 500u

static uint64_t now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

static int open_mark(int flags) {
    const char *dir = getenv("XDG_RUNTIME_DIR");
    if (!dir || dir[0] != '/') return -1;
    char path[512];
    int n = snprintf(path, sizeof(path), "%s/tailremote-remote-input", dir);
    if (n < 0 || (size_t)n >= sizeof(path)) return -1;
    return open(path, flags | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK, 0600);
}

void tr_remote_input_mark(void) {
    int fd = open_mark(O_WRONLY | O_CREAT);
    if (fd < 0) return;
    const uint64_t now = now_ms();
    ssize_t written = pwrite(fd, &now, sizeof(now), 0);
    (void)written;
    close(fd);
}

bool tr_remote_input_recent(void) {
    int fd = open_mark(O_RDONLY);
    if (fd < 0) return false;
    uint64_t last = 0;
    const ssize_t n = pread(fd, &last, sizeof(last), 0);
    close(fd);
    const uint64_t now = now_ms();
    return n == (ssize_t)sizeof(last) && last <= now && now - last < TR_REMOTE_INPUT_WINDOW_MS;
}
