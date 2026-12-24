#include "tr_host_internal.h"
#include "wol/tr_wol.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>

static void wake_fail(tr_wol_wake_result_t *out, int status, const char *error) {
    out->ok = false;
    out->http_status = status;
    snprintf(out->error, sizeof(out->error), "%s", error);
}

void tr_host_wake_mac(const char *mac, const char *broadcast, const char *hostname,
                      tr_wol_wake_result_t *out) {
    memset(out, 0, sizeof(*out));
    if (!tr_wol_normalize_mac(mac, out->mac)) {
        wake_fail(out, 400, "Invalid MAC address. Expected XX:XX:XX:XX:XX:XX.");
        return;
    }
    tr_lan_iface_t lans[16];
    size_t lan_n = tr_wol_active_lan_interfaces(lans, 16);
    char err[192] = {0};
    int status = 500;
    if (tr_wol_send_magic_packet(out->mac, broadcast && broadcast[0] ? broadcast : NULL,
                                 lans, lan_n, err, sizeof(err), &status) != 0) {
        wake_fail(out, status, err[0] ? err : "Could not send Wake-on-LAN packet.");
        return;
    }
    out->ok = true;
    snprintf(out->via, sizeof(out->via), "%s", hostname);
}

static size_t find_relays(const tr_ts_status_t *ts, int64_t deadline_ms,
                          tr_wol_online_peer_t *out, size_t cap) {
    const char *ids[TR_TS_MAX_PEERS];
    const char *names[TR_TS_MAX_PEERS];
    const char *dns_list[TR_TS_MAX_PEERS];
    size_t n = 0;
    for (size_t i = 0; i < ts->peer_count && n < TR_TS_MAX_PEERS; ++i) {
        const tr_ts_peer_t *tp = &ts->peers[i];
        if (!tp->online || !tp->dns[0]) continue;
        if (strcasecmp(tp->os, "ios") == 0 || strcasecmp(tp->os, "android") == 0) continue;
        ids[n] = tp->id;
        names[n] = tp->hostname;
        dns_list[n] = tp->dns;
        n++;
    }
    if (n == 0) return 0;
    int64_t probe_deadline = (int64_t)tr_host_now_ms() + (TR_WOL_WAKE_DEADLINE_MS / 2);
    if (probe_deadline > deadline_ms - 2500) probe_deadline = deadline_ms - 2500;
    return tr_wol_probe_online_peers_deadline(ids, names, dns_list, n, probe_deadline, out, cap);
}

bool tr_host_wake_peer(const char *query, const char *broadcast, const char *hostname,
                       uint16_t https_port, tr_ts_status_t *ts, tr_wol_wake_result_t *out) {
    memset(out, 0, sizeof(*out));
    bool refreshed = false;

    tr_wol_cached_peer_t cached_list[TR_WOL_MAX_CACHED_PEERS];
    size_t cached_n = tr_wol_cache_load(cached_list, TR_WOL_MAX_CACHED_PEERS);
    tr_wol_cached_peer_t found;
    tr_lan_iface_t targets[TR_WOL_MAX_PEER_LANS];
    size_t target_n = 0;
    if (tr_wol_cache_find_query(cached_list, cached_n, query, &found)) {
        target_n = tr_wol_resolve_interfaces(query, &found, targets, TR_WOL_MAX_PEER_LANS);
    }

    if (target_n == 0) {
        char mac[18];
        if (tr_wol_normalize_mac(query, mac)) {
            tr_host_wake_mac(mac, broadcast, hostname, out);
        } else {
            char msg[320];
            snprintf(msg, sizeof(msg), "No cached MAC address found for '%.120s'.", query);
            wake_fail(out, 404, msg);
        }
        return false;
    }

    tr_lan_iface_t lans[16];
    size_t lan_n = tr_wol_active_lan_interfaces(lans, 16);
    bool needs_relay = false;
    for (size_t i = 0; i < target_n && !needs_relay; ++i) {
        needs_relay = (targets[i].subnet[0] || targets[i].ip[0]) &&
                      !tr_wol_matches_subnet(lans, lan_n, targets[i].subnet, targets[i].ip);
    }

    int64_t deadline_ms = (int64_t)tr_host_now_ms() + TR_WOL_WAKE_DEADLINE_MS;
    tr_wol_online_peer_t relays[TR_WOL_MAX_CACHED_PEERS];
    size_t relay_n = 0;
    if (needs_relay) {
        tr_ts_status_t fresh;
        if (tr_tailscale_query(&fresh, https_port) == 0) {
            *ts = fresh;
            refreshed = true;
        }
        relay_n = find_relays(ts, deadline_ms, relays, TR_WOL_MAX_CACHED_PEERS);
    }
    tr_wol_wake_interfaces_deadline(targets, target_n,
                                    broadcast && broadcast[0] ? broadcast : NULL,
                                    relays, relay_n, hostname, lans, lan_n,
                                    NULL, NULL, NULL, deadline_ms, out);
    if (!out->ok && !out->error[0]) {
        wake_fail(out, out->http_status, "Could not send Wake-on-LAN packet.");
    }
    return refreshed;
}

char *tr_host_wake_result_json(const tr_wol_wake_result_t *wr, size_t *out_len) {
    tr_jb_t jb;
    tr_jb_init(&jb, 192);
    tr_jb_obj_begin(&jb);
    tr_jb_kv_bool(&jb, "ok", wr->ok);
    if (wr->ok) {
        tr_jb_kv_str(&jb, "mac", wr->mac);
        tr_jb_kv_str(&jb, "via", wr->via);
        tr_jb_kv_bool(&jb, "relayed", wr->relayed);
    } else {
        tr_jb_kv_str(&jb, "error", wr->error);
    }
    tr_jb_obj_end(&jb);
    return tr_jb_take(&jb, out_len);
}
