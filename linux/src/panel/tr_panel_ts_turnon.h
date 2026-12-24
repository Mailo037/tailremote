#pragma once

#include "tr_panel_ts_state.h"
#include "tr_tailscale.h"

#include <stdatomic.h>
#include <stdbool.h>

/* Programs used to turn Tailscale on; NULL = not installed. Tests pass scripts. */
typedef struct {
    const char *tailscale;
    const char *systemctl;
    const char *pkexec;
    const char *opener;
    int timeout_ms;      /* to reach the connected state */
    int auth_timeout_ms; /* while an administrator prompt may be open */
    int poll_ms;
} tr_ts_tools_t;

typedef struct {
    tr_ts_state_t state;
    bool sign_in_opened;
} tr_ts_turn_on_result_t;

/* Run `tailscale status --json`. *out_daemon_down is set if tailscaled is not running. */
tr_ts_state_t tr_panel_ts_probe(const char *ts_bin, tr_ts_status_t *out, bool *out_daemon_down);

/*
 * Blocking, for a worker thread. Starts tailscaled if it is stopped, then runs `tailscale up`
 * without any flags so no setting changes, and opens the sign-in page if one is needed.
 */
void tr_panel_ts_turn_on(const tr_ts_tools_t *tools, const atomic_bool *cancel,
                         tr_ts_turn_on_result_t *out);

/* Open an https page in the default browser. */
bool tr_panel_ts_open_page(const char *opener, const char *url);
