#include "tr_panel_child.h"
#include "tr_proc.h"
#include "util/tr_proc_internal.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static void nap_ms(int ms) {
    struct timespec ts = { .tv_sec = ms / 1000, .tv_nsec = (long)(ms % 1000) * 1000000L };
    nanosleep(&ts, NULL);
}

bool tr_panel_child_start(tr_panel_child_t *c, const char *const *argv, bool merge_stderr) {
    memset(c, 0, sizeof(*c));
    c->fd = -1;
    c->exit_code = -1;
    int pfd[2];
    if (!argv || !argv[0] || tr_proc_open_cloexec_pipe(pfd) != 0) return false;
    pid_t pid = fork();
    if (pid < 0) {
        close(pfd[0]);
        close(pfd[1]);
        return false;
    }
    if (pid == 0) {
        (void)dup2(pfd[1], STDOUT_FILENO);
        if (merge_stderr) (void)dup2(pfd[1], STDERR_FILENO);
        tr_proc_redirect_devnull(false, !merge_stderr);
        tr_proc_close_fds_from(3);
        execvp(argv[0], (char *const *)argv);
        _exit(127);
    }
    close(pfd[1]);
    (void)fcntl(pfd[0], F_SETFL, O_NONBLOCK);
    c->pid = pid;
    c->fd = pfd[0];
    return true;
}

static void drain(tr_panel_child_t *c) {
    while (c->fd >= 0) {
        char scratch[512];
        ssize_t n = read(c->fd, scratch, sizeof(scratch));
        if (n < 0 && errno == EINTR) continue;
        if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) return;
        if (n <= 0) {
            close(c->fd);
            c->fd = -1;
            return;
        }
        size_t room = sizeof(c->out) - 1 - c->len;
        size_t take = (size_t)n < room ? (size_t)n : room;
        memcpy(c->out + c->len, scratch, take);
        c->len += take;
        c->out[c->len] = '\0';
    }
}

static void close_output(tr_panel_child_t *c) {
    if (c->fd >= 0) close(c->fd);
    c->fd = -1;
}

bool tr_panel_child_poll(tr_panel_child_t *c) {
    drain(c);
    if (c->pid <= 0) return true;
    int st = 0;
    pid_t r = waitpid(c->pid, &st, WNOHANG);
    if (r == 0 || (r < 0 && errno == EINTR)) return false;
    c->pid = 0;
    c->exit_code = (r > 0 && WIFEXITED(st)) ? WEXITSTATUS(st) : -1;
    drain(c); /* output written just before the exit */
    close_output(c);
    return true;
}

void tr_panel_child_stop(tr_panel_child_t *c) {
    for (int i = 0; c->pid > 0 && i < 50; ++i) {
        if (i == 0) (void)kill(c->pid, SIGTERM);
        if (i == 30) (void)kill(c->pid, SIGKILL);
        if (tr_panel_child_poll(c)) break;
        nap_ms(10);
    }
    /* A root-owned child cannot be signalled; init reaps it after the panel has closed. */
    close_output(c);
    c->pid = 0;
}

int tr_panel_child_wait(tr_panel_child_t *c, int timeout_ms, const atomic_bool *cancel) {
    int waited = 0;
    while (!tr_panel_child_poll(c)) {
        if ((timeout_ms >= 0 && waited >= timeout_ms) || (cancel && atomic_load(cancel))) {
            tr_panel_child_stop(c);
            return -1;
        }
        nap_ms(25);
        waited += 25;
    }
    return c->exit_code;
}
