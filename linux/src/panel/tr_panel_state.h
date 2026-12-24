#pragma once

#include "MiniQr.h"
#include "tr_device_custom.h"
#include "tr_panel.h"
#include "tr_panel_ts_state.h"
#include "tr_settings.h"
#include "tr_tailscale.h"
#include "wol/tr_wol.h"

#ifndef TAILREMOTE_VERSION
#define TAILREMOTE_VERSION "2.0.0"
#endif

typedef enum {
    TR_TAB_TAILSCALE = 0,
    TR_TAB_DIRECT = 1,
} tr_share_tab_t;

typedef struct {
    char id[128];
    char hostname[128];
    char dns[256];
    char ipv4[64];
    char ipv6[64];
    char url[300];
    char relay[64];
    tr_lan_iface_t wol_lans[TR_WOL_MAX_PEER_LANS];
    size_t wol_lan_count;
    bool online;
    bool viewing;
    bool incoming;
    bool is_relayed;
    bool can_wake;
    bool is_desktop;
    int latency_ms; /* < 0 if unknown */
    int probe_misses;
    int64_t last_seen_epoch;

    /* Transient UI states matching macOS / Windows Hub */
    int64_t connecting_until_ms;
    int64_t waking_until_ms;
    int64_t copied_until_ms;
    char pending_wake_feedback[96];
    bool pending_wake_is_err;
    char wake_feedback[96];
    bool wake_feedback_is_err;
    int64_t wake_feedback_until_ms;
} tr_panel_peer_t;

typedef struct {
    char hostname[128];
    char url[300];
    char version[64];
    char network_error[192];
    tr_ts_state_t ts_state;
    bool ts_turning_on;
    bool ts_turn_on_failed;
    int64_t ts_settle_until_ms; /* sharing may still start up after Tailscale was turned on */
    bool host_running;
    uint16_t host_port;
    int active_sessions;
    int display_count;
    bool launch_at_login;
    bool server_decorations;
    int shadow_pad;

    /* Share tab & Direct Network (LAN / VPN) */
    tr_share_tab_t share_tab;
    bool direct_enabled;
    uint16_t direct_port;
    char direct_token[64];
    char direct_addrs[8][64];
    size_t direct_addr_count;
    size_t direct_addr_index;
    char direct_url[300];
    uint8_t direct_qr_buf[MINIQR_BUF_LEN];
    bool direct_qr_valid;
    char direct_qr_url[300];
    int64_t direct_copied_until_ms;
    char direct_error[128];
    bool port_editing;
    char port_buf[8];
    bool port_err;

    /* Cached AI CLI detection for One-Click Fix with AI */
    bool has_ai_cli;
    char ai_cli_name[32];

    tr_panel_peer_t peers[TR_TS_MAX_PEERS];
    size_t peer_count;
    bool peers_scanning;
    char incoming_ips[16][64];
    size_t incoming_ip_count;

    uint8_t qr_buf[MINIQR_BUF_LEN];
    bool qr_valid;
    char qr_url[300];

    /* In-app update notification */
    bool update_available;
    bool update_sheet_open;
    char update_latest[64];
    char update_notes[512];
    char update_release_url[320];
    char update_pkg_url[320];
    char update_sha256[65];

    int64_t copied_until_ms;
    char toast_text[128];
    int64_t toast_until_ms;

    /* Names and icons this user gave to devices (owned by the panel, NULL in snapshots) */
    tr_device_customs_t *devices;
    bool has_image_picker;

    /* Device menu. The peer is a copy because the list can refresh while the menu is open. */
    bool menu_open;
    tr_panel_peer_t menu_peer;
    double menu_x;
    double menu_y;
    double menu_flip_y; /* bottom edge to use when the menu does not fit below menu_y */

    /* Device editor */
    bool editor_open;
    tr_panel_peer_t editor_peer;
    tr_text_edit_t editor_name;
    int editor_icon; /* TR_DEVICE_ICON_COUNT = custom image */
    bool editor_icon_touched;
    bool editor_can_reset;
    uint8_t *editor_image; /* owned */
} tr_panel_state_t;

int64_t tr_panel_monotonic_ms(void);
void tr_panel_update_direct_url_and_qr(tr_panel_state_t *st);
bool tr_panel_autostart_is_enabled(void);
bool tr_panel_autostart_set_enabled(bool enable);
void tr_panel_sync_peer_incoming_flags(tr_panel_state_t *st);
bool tr_panel_local_http_request(uint16_t port, const char *method, const char *path,
                                 const char *json_body, int timeout_ms,
                                 char *resp_buf, size_t resp_cap,
                                 const char **body_out, size_t *body_len_out,
                                 int *http_status_out);
bool tr_panel_post_local_direct(uint16_t port, const char *json_body, tr_panel_state_t *st,
                                char *err_out, size_t err_cap);
void tr_panel_init_state_defaults(tr_panel_state_t *st);
void tr_panel_refresh_live_state(tr_panel_state_t *st, uint16_t host_port, bool fuzz_mode);
void tr_panel_merge_live_state(tr_panel_state_t *dst, const tr_panel_state_t *src);
void tr_panel_populate_preview_state(tr_panel_state_t *st);
void tr_panel_apply_preview_update_sheet(tr_panel_state_t *st, bool force_open);

/* Tailscale state and labels (tr_panel_ts_state.c) */
bool tr_panel_ts_needs_action(const tr_panel_state_t *st);
bool tr_panel_ts_is_on(const tr_panel_state_t *st);
tr_share_mode_t tr_panel_share_mode(const tr_panel_state_t *st);
const char *tr_panel_ts_state_label(const tr_panel_state_t *st);
const char *tr_panel_ts_button_label(const tr_panel_state_t *st);
const char *tr_panel_share_hint(const tr_panel_state_t *st, bool *out_warn);
tr_title_status_t tr_panel_title_status(const tr_panel_state_t *st, char *out, size_t cap);

/* Device names */
const char *tr_panel_peer_label(const tr_panel_state_t *st, const tr_panel_peer_t *peer);
const char *tr_panel_peer_key(const tr_panel_peer_t *peer);
int tr_panel_find_peer(const tr_panel_state_t *st, const tr_panel_peer_t *peer);

/* Apply TAILREMOTE_PREVIEW_* to a preview state (tr_panel_preview.c) */
void tr_panel_apply_preview_env(tr_panel_state_t *st);
