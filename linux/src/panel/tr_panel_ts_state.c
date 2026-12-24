#include "tr_panel_state.h"

#include <stdio.h>
#include <string.h>

tr_ts_state_t tr_panel_ts_state_from_backend(const char *backend) {
    if (!backend) return TR_TS_STATE_UNKNOWN;
    if (strcmp(backend, "Running") == 0) return TR_TS_STATE_ON;
    if (strcmp(backend, "Starting") == 0) return TR_TS_STATE_STARTING;
    if (strcmp(backend, "Stopped") == 0 || strcmp(backend, "NoState") == 0) return TR_TS_STATE_OFF;
    if (strcmp(backend, "NeedsLogin") == 0) return TR_TS_STATE_SIGN_IN;
    return TR_TS_STATE_UNKNOWN;
}

bool tr_panel_ts_needs_action(const tr_panel_state_t *st) {
    return st->ts_turning_on || st->ts_state == TR_TS_STATE_MISSING ||
           st->ts_state == TR_TS_STATE_OFF || st->ts_state == TR_TS_STATE_SIGN_IN;
}

bool tr_panel_ts_is_on(const tr_panel_state_t *st) {
    return !st->ts_turning_on &&
           (st->ts_state == TR_TS_STATE_ON || (st->ts_state == TR_TS_STATE_UNKNOWN && st->url[0]));
}

tr_share_mode_t tr_panel_share_mode(const tr_panel_state_t *st) {
    if (tr_panel_ts_needs_action(st)) return TR_SHARE_TS_ACTION;
    if (tr_panel_ts_is_on(st) && st->url[0] && !st->network_error[0]) return TR_SHARE_LINK;
    if (st->ts_state == TR_TS_STATE_STARTING || st->ts_settle_until_ms > 0 ||
        (st->ts_state == TR_TS_STATE_UNKNOWN && !st->url[0] && !st->network_error[0])) {
        return TR_SHARE_WAITING;
    }
    return TR_SHARE_AI_FIX;
}

const char *tr_panel_ts_state_label(const tr_panel_state_t *st) {
    if (st->ts_turning_on) return "Tailscale is connecting…";
    switch (st->ts_state) {
    case TR_TS_STATE_MISSING:  return "Tailscale not installed";
    case TR_TS_STATE_OFF:      return "Tailscale off";
    case TR_TS_STATE_SIGN_IN:  return "Signed out of Tailscale";
    case TR_TS_STATE_STARTING: return "Tailscale is connecting…";
    case TR_TS_STATE_ON:       return "Tailscale on";
    default:                   return st->url[0] ? "Tailscale on" : "";
    }
}

const char *tr_panel_ts_button_label(const tr_panel_state_t *st) {
    if (st->ts_turning_on) return "Turning on…";
    if (tr_panel_share_mode(st) == TR_SHARE_WAITING) return "Connecting…";
    switch (st->ts_state) {
    case TR_TS_STATE_MISSING: return "Install Tailscale";
    case TR_TS_STATE_SIGN_IN: return "Sign in to Tailscale";
    default:                  return "Turn on Tailscale";
    }
}

const char *tr_panel_share_hint(const tr_panel_state_t *st, bool *out_warn) {
    bool warn = false;
    const char *hint;
    switch (tr_panel_share_mode(st)) {
    case TR_SHARE_LINK:
        hint = "Scan with your phone, or copy the link";
        break;
    case TR_SHARE_TS_ACTION:
        warn = st->ts_turn_on_failed && !st->ts_turning_on;
        hint = warn ? "Couldn’t turn on Tailscale. Try the Tailscale app."
                    : "Not reachable over Tailscale right now";
        break;
    case TR_SHARE_WAITING:
        hint = "Connecting to Tailscale…";
        break;
    default:
        warn = true;
        hint = "Tailscale needs attention";
        break;
    }
    if (out_warn) *out_warn = warn;
    return hint;
}

tr_title_status_t tr_panel_title_status(const tr_panel_state_t *st, char *out, size_t cap) {
    bool ts = tr_panel_share_mode(st) == TR_SHARE_LINK;
    bool lan = st->direct_enabled && !st->direct_error[0];
    tr_title_status_t status = TR_TITLE_READY;
    const char *text = "Ready";
    char connected[32];
    if (!ts && !lan) {
        status = TR_TITLE_OFFLINE;
        text = "Offline";
    } else if (!st->host_running && st->display_count <= 0) {
        status = TR_TITLE_NO_DISPLAY;
        text = "No Display";
    } else if (st->active_sessions > 0) {
        status = TR_TITLE_CONNECTED;
        snprintf(connected, sizeof(connected), "%d connected", st->active_sessions);
        text = connected;
    } else if (!ts) {
        status = TR_TITLE_LAN_ONLY;
        text = "LAN only";
    }
    if (out && cap) snprintf(out, cap, "%s", text);
    return status;
}

const char *tr_panel_peer_label(const tr_panel_state_t *st, const tr_panel_peer_t *peer) {
    const tr_device_custom_t *c = tr_device_customs_find(st->devices, peer->id, peer->dns);
    return c && c->name[0] ? c->name : peer->hostname;
}

const char *tr_panel_peer_key(const tr_panel_peer_t *peer) {
    return peer->id[0] ? peer->id : peer->dns;
}

int tr_panel_find_peer(const tr_panel_state_t *st, const tr_panel_peer_t *peer) {
    const char *key = tr_panel_peer_key(peer);
    if (!key[0]) return -1;
    for (size_t i = 0; i < st->peer_count; ++i) {
        if (strcmp(tr_panel_peer_key(&st->peers[i]), key) == 0) return (int)i;
    }
    return -1;
}
