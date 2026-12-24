/* Runs the Tailscale button of the share card without blocking the window. */
#include "tr_panel_internal.h"
#include "tr_proc.h"

#include <stdlib.h>
#include <unistd.h>

#define INSTALL_PAGE "https://tailscale.com/download/linux"

enum { SETTLE_MS = 30000 };

void tr_panel_wake_loop(tr_wl_panel_t *p) {
    if (p->wake_evfd < 0) return;
    uint64_t one = 1;
    ssize_t wr = write(p->wake_evfd, &one, sizeof(one));
    (void)wr;
}

static const char *opener(void) {
    return tr_proc_find_in_path("xdg-open") ? "xdg-open" : NULL;
}

static void *turn_on_worker(void *arg) {
    tr_wl_panel_t *p = (tr_wl_panel_t *)arg;
    char bin[PATH_MAX];
    tr_ts_tools_t tools = {
        .tailscale = tr_tailscale_bin_path(bin, sizeof(bin)) ? bin : NULL,
        .systemctl = tr_proc_find_in_path("systemctl") ? "systemctl" : NULL,
        .pkexec = tr_proc_find_in_path("pkexec") ? "pkexec" : NULL,
        .opener = opener(),
        .timeout_ms = 25000,
        .auth_timeout_ms = 120000,
        .poll_ms = 400,
    };
    tr_panel_ts_turn_on(&tools, &p->ts_cancel, &p->ts_result);
    atomic_store(&p->ts_done, true);
    tr_panel_wake_loop(p);
    return NULL;
}

void tr_panel_action_tailscale(tr_wl_panel_t *p) {
    tr_panel_state_t *st = &p->state;
    if (st->ts_turning_on || p->ts_thread_active) return;
    if (p->cfg.fuzz_steps > 0) { /* never touch the real Tailscale */
        st->ts_state = TR_TS_STATE_ON;
        tr_panel_relayout(p);
        return;
    }
    if (st->ts_state == TR_TS_STATE_MISSING) {
        if (!tr_panel_ts_open_page(opener(), INSTALL_PAGE)) {
            tr_panel_show_toast(p, "Could not open the default browser", 2200);
        }
        return;
    }
    atomic_store(&p->ts_done, false);
    atomic_store(&p->ts_cancel, false);
    st->ts_turn_on_failed = false;
    if (pthread_create(&p->ts_thread, NULL, turn_on_worker, p) == 0) {
        p->ts_thread_active = true;
        st->ts_turning_on = true;
    } else {
        st->ts_turn_on_failed = true;
    }
    tr_panel_relayout(p);
}

void tr_panel_poll_tailscale_result(tr_wl_panel_t *p) {
    if (!p->ts_thread_active || !atomic_load(&p->ts_done)) return;
    pthread_join(p->ts_thread, NULL);
    p->ts_thread_active = false;

    tr_panel_state_t *st = &p->state;
    st->ts_turning_on = false;
    if (p->ts_result.state != TR_TS_STATE_UNKNOWN) st->ts_state = p->ts_result.state;
    bool on = p->ts_result.state == TR_TS_STATE_ON;
    st->ts_turn_on_failed = !on && !p->ts_result.sign_in_opened;
    /* The host needs a moment to notice Tailscale and share its address again. */
    if (on) st->ts_settle_until_ms = tr_panel_monotonic_ms() + SETTLE_MS;
    tr_panel_invalidate_refresh(p);
    tr_panel_start_refresh_async(p);
    tr_panel_start_peer_probe_async(p);
    tr_panel_relayout(p);
}

void tr_panel_cleanup_tailscale(tr_wl_panel_t *p) {
    if (!p->ts_thread_active) return;
    atomic_store(&p->ts_cancel, true);
    pthread_join(p->ts_thread, NULL);
    p->ts_thread_active = false;
}
