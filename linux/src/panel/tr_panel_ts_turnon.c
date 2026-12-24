#include "tr_panel_ts_turnon.h"
#include "tr_panel_child.h"
#include "tr_proc.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static int64_t now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static bool contains_any(const char *text, const char *const *needles) {
    for (size_t i = 0; needles[i]; ++i) {
        if (strcasestr(text, needles[i])) return true;
    }
    return false;
}

/* The CLI only says on stderr that it cannot reach the daemon. */
static bool daemon_is_down(const char *ts_bin) {
    static const char *const k_down[] = { "failed to connect to local tailscale", "not running",
                                          "doesn't appear to be running", NULL };
    const char *argv[] = { ts_bin, "status", "--json", NULL };
    tr_panel_child_t c;
    if (!tr_panel_child_start(&c, argv, true)) return false;
    int code = tr_panel_child_wait(&c, 5000, NULL);
    return code > 0 && code != 127 && contains_any(c.out, k_down);
}

tr_ts_state_t tr_panel_ts_probe(const char *ts_bin, tr_ts_status_t *out, bool *out_daemon_down) {
    if (out_daemon_down) *out_daemon_down = false;
    int rc = tr_tailscale_query_with_bin(ts_bin, out, TR_TS_DEFAULT_HTTPS_PORT);
    if (!ts_bin || !ts_bin[0]) return TR_TS_STATE_MISSING;
    if (rc == 0 || out->available) return tr_panel_ts_state_from_backend(out->backend_state);
    if (!daemon_is_down(ts_bin)) return TR_TS_STATE_UNKNOWN;
    if (out_daemon_down) *out_daemon_down = true;
    return TR_TS_STATE_OFF;
}

bool tr_panel_ts_open_page(const char *opener, const char *url) {
    if (!opener || !url || strncmp(url, "https://", 8) != 0 || !url[8]) return false;
    for (const unsigned char *p = (const unsigned char *)url; *p; ++p) {
        if (*p <= 0x20 || *p >= 0x7F) return false;
    }
    const char *argv[] = { opener, url, NULL };
    const char *unset_display[] = { "DISPLAY", NULL };
    return tr_proc_spawn_detached(argv, getenv("WAYLAND_DISPLAY") ? unset_display : NULL) == 0;
}

static bool start_daemon(const tr_ts_tools_t *t, const atomic_bool *cancel) {
    if (!t->systemctl) return false;
    /* polkit asks through the desktop's own agent. */
    const char *argv[] = { t->systemctl, "start", "tailscaled", NULL };
    tr_panel_child_t c;
    if (!tr_panel_child_start(&c, argv, true)) return false;
    if (tr_panel_child_wait(&c, t->auth_timeout_ms, cancel) == 0) return true;
    if (!t->pkexec || !strcasestr(c.out, "interactive authentication required")) return false;
    const char *elevated[] = { t->pkexec, t->systemctl, "start", "tailscaled", NULL };
    return tr_panel_child_start(&c, elevated, true) &&
           tr_panel_child_wait(&c, t->auth_timeout_ms, cancel) == 0;
}

void tr_panel_ts_turn_on(const tr_ts_tools_t *t, const atomic_bool *cancel,
                         tr_ts_turn_on_result_t *out) {
    static const char *const k_denied[] = { "access denied", "permission denied", "must be root",
                                            "--operator", NULL };
    const char *up[] = { t->tailscale, "up", NULL };
    const char *elevated_up[] = { t->pkexec, t->tailscale, "up", NULL };

    memset(out, 0, sizeof(*out));
    tr_ts_status_t *status = (tr_ts_status_t *)calloc(1, sizeof(*status));
    if (!status) return;
    bool daemon_down = false;
    out->state = tr_panel_ts_probe(t->tailscale, status, &daemon_down);
    if (out->state == TR_TS_STATE_MISSING ||
        (daemon_down && !start_daemon(t, cancel))) {
        free(status);
        return;
    }

    tr_panel_child_t child = { .pid = 0, .fd = -1 };
    bool running = false, sent = false, elevated = false;
    int64_t deadline = now_ms() + t->timeout_ms;
    while (!atomic_load(cancel) && now_ms() < deadline) {
        tr_ts_state_t state = tr_panel_ts_probe(t->tailscale, status, NULL);
        if (state != TR_TS_STATE_UNKNOWN) out->state = state;
        if (state == TR_TS_STATE_MISSING || state == TR_TS_STATE_ON) break;
        if (state == TR_TS_STATE_SIGN_IN && status->auth_url[0]) {
            /* `tailscale up` keeps waiting for the browser; the daemon finishes the sign-in. */
            out->sign_in_opened = tr_panel_ts_open_page(t->opener, status->auth_url);
            break;
        }
        if (running && tr_panel_child_poll(&child)) {
            running = false;
            if (child.exit_code != 0) {
                /* Users who are not the Tailscale operator need an administrator. */
                if (elevated || !t->pkexec || !contains_any(child.out, k_denied)) break;
                elevated = true;
                running = tr_panel_child_start(&child, elevated_up, true);
                if (!running) break;
                deadline = now_ms() + t->auth_timeout_ms;
            }
        } else if (!sent && (state == TR_TS_STATE_OFF || state == TR_TS_STATE_SIGN_IN)) {
            sent = true;
            running = tr_panel_child_start(&child, up, true);
            if (!running) break;
        }
        struct timespec nap = { .tv_sec = t->poll_ms / 1000,
                                .tv_nsec = (long)(t->poll_ms % 1000) * 1000000L };
        nanosleep(&nap, NULL);
    }
    if (running) tr_panel_child_stop(&child);
    free(status);
}
