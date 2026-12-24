#pragma once

/* Tailscale state of this computer as the panel shows it (same states as the Windows panel). */
typedef enum {
    TR_TS_STATE_UNKNOWN = 0, /* not asked yet, or a single status call failed */
    TR_TS_STATE_MISSING,
    TR_TS_STATE_OFF,
    TR_TS_STATE_SIGN_IN,
    TR_TS_STATE_STARTING,
    TR_TS_STATE_ON,
} tr_ts_state_t;

/* What the lower part of the Tailscale share card offers. */
typedef enum {
    TR_SHARE_LINK = 0,  /* copy link + QR code */
    TR_SHARE_TS_ACTION, /* turn on / sign in / install */
    TR_SHARE_WAITING,   /* Tailscale is still connecting */
    TR_SHARE_AI_FIX,    /* Tailscale is on, but sharing fails */
} tr_share_mode_t;

typedef enum {
    TR_TITLE_OFFLINE = 0,
    TR_TITLE_NO_DISPLAY,
    TR_TITLE_CONNECTED,
    TR_TITLE_LAN_ONLY,
    TR_TITLE_READY,
} tr_title_status_t;

tr_ts_state_t tr_panel_ts_state_from_backend(const char *backend_state);
