#pragma once

#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <sys/types.h>

/*
 * A child process that is polled instead of waited for. Unlike tr_proc_capture() it never blocks
 * on a child that cannot be killed, which matters for pkexec: once authorised it runs as root.
 */
typedef struct {
    pid_t pid; /* > 0 while running */
    int fd;    /* captured output, -1 once closed */
    char out[4096];
    size_t len;
    int exit_code; /* valid once the child ended; -1 if it was killed by a signal */
} tr_panel_child_t;

bool tr_panel_child_start(tr_panel_child_t *c, const char *const *argv, bool merge_stderr);
/* Collect output. Returns true once the child has ended. */
bool tr_panel_child_poll(tr_panel_child_t *c);
/* Ask the child to stop and reap it if it does so quickly. */
void tr_panel_child_stop(tr_panel_child_t *c);
/* Wait for the end, a timeout (< 0 = none) or cancellation. Returns the exit code or -1. */
int tr_panel_child_wait(tr_panel_child_t *c, int timeout_ms, const atomic_bool *cancel);
