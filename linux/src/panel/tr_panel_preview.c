/* TAILREMOTE_PREVIEW_* variables that put the preview renderer into a specific state. */
#include "tr_panel_icons.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *env(const char *name) {
    const char *v = getenv(name);
    return v ? v : "";
}

static bool env_on(const char *name) {
    const char *v = env(name);
    return v[0] && strcmp(v, "0") != 0;
}

void tr_panel_apply_preview_env(tr_panel_state_t *st) {
    static tr_device_customs_t devices = { .memory_only = true };
    st->devices = &devices;
    st->has_image_picker = !env_on("TAILREMOTE_PREVIEW_NO_PICKER");

    const char *host = env("TAILREMOTE_PREVIEW_HOST");
    if (host[0]) snprintf(st->hostname, sizeof(st->hostname), "%s", host);
    if (strcmp(env("TAILREMOTE_PREVIEW_TAB"), "direct") == 0) st->share_tab = TR_TAB_DIRECT;
    if (env_on("TAILREMOTE_PREVIEW_LAN")) {
        st->direct_enabled = true;
        snprintf(st->direct_addrs[1], sizeof(st->direct_addrs[1]), "10.0.0.7");
        st->direct_addr_count = 2;
        tr_panel_update_direct_url_and_qr(st);
    }

    static const struct {
        const char *name;
        tr_ts_state_t state;
        bool busy, failed;
    } k_ts[] = {
        { "off", TR_TS_STATE_OFF, false, false },
        { "busy", TR_TS_STATE_OFF, true, false },
        { "failed", TR_TS_STATE_OFF, false, true },
        { "signin", TR_TS_STATE_SIGN_IN, false, false },
        { "missing", TR_TS_STATE_MISSING, false, false },
        { "starting", TR_TS_STATE_STARTING, false, false },
    };
    st->ts_state = TR_TS_STATE_ON;
    for (size_t i = 0; i < sizeof(k_ts) / sizeof(k_ts[0]); ++i) {
        if (strcmp(env("TAILREMOTE_PREVIEW_TAILSCALE"), k_ts[i].name) != 0) continue;
        st->ts_state = k_ts[i].state;
        st->ts_turning_on = k_ts[i].busy;
        st->ts_turn_on_failed = k_ts[i].failed;
    }
    if (strcmp(env("TAILREMOTE_PREVIEW_TAILSCALE"), "error") == 0) {
        snprintf(st->network_error, sizeof(st->network_error), "serve failed");
    }

    if (env_on("TAILREMOTE_PREVIEW_CONNECTED")) {
        st->active_sessions = 1;
        st->peers[0].incoming = true;
    }
    const char *count = env("TAILREMOTE_PREVIEW_PEERS");
    if (count[0]) {
        size_t n = (size_t)strtoul(count, NULL, 10);
        if (n > TR_TS_MAX_PEERS) n = TR_TS_MAX_PEERS;
        for (size_t i = st->peer_count; i < n; ++i) {
            st->peers[i] = st->peers[i % 3];
            snprintf(st->peers[i].hostname, sizeof(st->peers[i].hostname), "device-%zu", i + 1);
            snprintf(st->peers[i].dns, sizeof(st->peers[i].dns), "device-%zu.tail9a2f.ts.net", i + 1);
        }
        st->peer_count = n;
    }
    if (env_on("TAILREMOTE_PREVIEW_CUSTOM")) {
        (void)tr_device_customs_put(&devices, tr_panel_peer_key(&st->peers[0]), "Mein MacBook", "gaming", NULL, NULL);
        (void)tr_device_customs_put(&devices, tr_panel_peer_key(&st->peers[1]), "", "server", NULL, NULL);
    }
}
