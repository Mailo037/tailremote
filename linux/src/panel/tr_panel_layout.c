#include "tr_panel_view.h"

#include <ctype.h>
#include <math.h>
#include <string.h>

tr_rgba_t tr_panel_rgba_make(double r, double g, double b, double a) {
    tr_rgba_t c = { r, g, b, a };
    return c;
}

tr_rgba_t tr_panel_rgba_with_alpha(tr_rgba_t c, double a) {
    c.a = a;
    return c;
}

static tr_rgba_t rgba_mix(tr_rgba_t a, tr_rgba_t b, double t) {
    if (t < 0.0) t = 0.0;
    if (t > 1.0) t = 1.0;
    tr_rgba_t out = {
        a.r + (b.r - a.r) * t,
        a.g + (b.g - a.g) * t,
        a.b + (b.b - a.b) * t,
        a.a + (b.a - a.a) * t,
    };
    return out;
}

static int hex_nibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
    return -1;
}

static bool parse_hex_color(const char *s, tr_rgba_t *out) {
    if (!s || s[0] != '#') return false;
    size_t len = strlen(s);
    if (len == 4) {
        int r = hex_nibble(s[1]), g = hex_nibble(s[2]), b = hex_nibble(s[3]);
        if (r < 0 || g < 0 || b < 0) return false;
        *out = tr_panel_rgba_make((r * 17) / 255.0, (g * 17) / 255.0, (b * 17) / 255.0, 1.0);
        return true;
    }
    if (len == 7 || len == 9) {
        int v[8];
        for (size_t i = 0; i < len - 1; ++i) {
            v[i] = hex_nibble(s[1 + i]);
            if (v[i] < 0) return false;
        }
        double r = (v[0] * 16 + v[1]) / 255.0;
        double g = (v[2] * 16 + v[3]) / 255.0;
        double b = (v[4] * 16 + v[5]) / 255.0;
        double a = (len == 9) ? ((v[6] * 16 + v[7]) / 255.0) : 1.0;
        *out = tr_panel_rgba_make(r, g, b, a);
        return true;
    }
    return false;
}

static double srgb_linearize(double c) {
    return (c <= 0.04045) ? (c / 12.92) : pow((c + 0.055) / 1.055, 2.4);
}

static double relative_luminance(tr_rgba_t c) {
    return 0.2126 * srgb_linearize(c.r)
         + 0.7152 * srgb_linearize(c.g)
         + 0.0722 * srgb_linearize(c.b);
}

static double contrast_ratio(tr_rgba_t a, tr_rgba_t b) {
    double la = relative_luminance(a);
    double lb = relative_luminance(b);
    double hi = (la > lb) ? la : lb;
    double lo = (la > lb) ? lb : la;
    return (hi + 0.05) / (lo + 0.05);
}

tr_rgba_t tr_panel_pick_wcag_button_fg(tr_rgba_t button_bg) {
    tr_rgba_t light_fg = tr_panel_rgba_make(1.0, 1.0, 1.0, 1.0);
    tr_rgba_t dark_fg = tr_panel_rgba_make(16.0 / 255.0, 17.0 / 255.0, 19.0 / 255.0, 1.0);
    return (contrast_ratio(button_bg, light_fg) >= contrast_ratio(button_bg, dark_fg))
        ? light_fg
        : dark_fg;
}

static void format_theme_display_name(const char *raw, char *out, size_t cap) {
    if (!raw || !raw[0]) {
        out[0] = '\0';
        return;
    }
    size_t j = 0;
    bool cap_next = true;
    for (size_t i = 0; raw[i] && j + 1 < cap; ++i) {
        char ch = raw[i];
        if (ch == '-' || ch == '_' || ch == ' ') {
            out[j++] = ' ';
            cap_next = true;
        } else {
            out[j++] = cap_next ? (char)toupper((unsigned char)ch) : ch;
            cap_next = false;
        }
    }
    out[j] = '\0';
}

static tr_rgba_t rgb(unsigned hex) {
    return tr_panel_rgba_make((hex >> 16 & 255u) / 255.0, (hex >> 8 & 255u) / 255.0, (hex & 255u) / 255.0, 1.0);
}

void tr_panel_build_palette(const tr_omarchy_theme_t *theme, tr_palette_t *p) {
    memset(p, 0, sizeof(*p));
    p->bg = rgb(0x0e0e0f);
    p->fg = rgb(0xf1f1f2);
    p->accent = rgb(0x8fb4e8);
    p->destructive = rgb(0xe5686a);
    p->warning = rgb(0xe0b46a);
    bool own_theme = true; /* TailRemote's own light or dark theme, not the user's Omarchy theme */

    if (theme && theme->detected) {
        p->omarchy_detected = true;
        format_theme_display_name(theme->theme_name, p->theme_name, sizeof(p->theme_name));
        own_theme = strncmp(theme->theme_name, "TailRemote ", 11) == 0;
        (void)parse_hex_color(theme->bg, &p->bg);
        (void)parse_hex_color(theme->fg, &p->fg);
        (void)parse_hex_color(theme->accent, &p->accent);
        tr_rgba_t c;
        if (parse_hex_color(theme->color3, &c) && contrast_ratio(c, p->bg) >= 2.8) p->warning = c;
        if (parse_hex_color(theme->color1, &c) && contrast_ratio(c, p->bg) >= 2.8) p->destructive = c;
    }

    const tr_rgba_t white = rgb(0xffffff), black = rgb(0x000000);
    const tr_rgba_t bg = p->bg, fg = p->fg;
    p->is_light = (relative_luminance(bg) > 0.42);
    if (own_theme && p->is_light) {
        p->surface = white;
        p->btn_secondary = rgb(0xeceef3);
        p->btn_secondary_hover = rgb(0xe0e2e8);
        p->hover = rgb(0xf4f5f8);
        p->fg_muted = rgb(0x6e7078);
        p->good = rgb(0x46484e);
        p->toggle_off = rgb(0xdadce2);
    } else if (own_theme) {
        p->surface = rgb(0x1a1a1c);
        p->btn_secondary = rgb(0x27272a);
        p->btn_secondary_hover = rgb(0x343438);
        p->hover = p->btn_secondary;
        p->fg_muted = rgb(0x96969c);
        p->good = rgb(0xb5b5b8);
        p->toggle_off = p->btn_secondary;
    } else {
        /* The same steps between the surfaces, derived from the user's theme colours. */
        p->surface = p->is_light ? rgba_mix(bg, white, 0.72) : rgba_mix(bg, fg, 0.053);
        p->btn_secondary = rgba_mix(bg, fg, p->is_light ? 0.07 : 0.11);
        p->btn_secondary_hover = rgba_mix(bg, fg, p->is_light ? 0.12 : 0.167);
        p->hover = p->is_light ? rgba_mix(bg, fg, 0.035) : p->btn_secondary;
        p->fg_muted = rgba_mix(bg, fg, 0.62);
        p->good = rgba_mix(bg, fg, 0.75);
        p->toggle_off = p->is_light ? rgba_mix(bg, fg, 0.14) : p->btn_secondary;
    }
    p->press = p->btn_secondary_hover;
    p->btn_secondary_press = p->btn_secondary_hover;
    p->btn_secondary_border = tr_panel_rgba_with_alpha(fg, 0.0);
    p->btn_secondary_fg = fg;
    p->fg_secondary = p->fg_muted;
    p->seg_track = p->is_light ? p->btn_secondary : p->surface;
    p->seg_active = p->is_light ? p->surface : p->btn_secondary_hover;

    p->accent_hover = rgba_mix(p->accent, p->is_light ? black : white, 0.18);
    p->accent_press = p->accent;
    p->accent_fg = tr_panel_pick_wcag_button_fg(p->accent);
    p->accent_bg = tr_panel_rgba_with_alpha(p->accent, p->is_light ? 0.12 : 0.16);
    p->accent_icon = (contrast_ratio(p->accent, p->surface) >= 3.0) ? p->accent : rgba_mix(p->accent, fg, 0.35);
}

bool tr_panel_rect_contains(tr_rect_t r, double x, double y) {
    return x >= r.x && x <= (r.x + r.w) && y >= r.y && y <= (r.y + r.h);
}

int tr_panel_compute_shadow_pad(bool compositor_sized, bool server_decorations, bool is_omarchy_hypr) {
    if (compositor_sized || server_decorations || is_omarchy_hypr) return 0;
    return TR_SHADOW_PAD;
}

static double share_card_height(const tr_panel_state_t *st) {
    bool collapsed = st && st->share_tab == TR_TAB_DIRECT && !st->direct_enabled;
    bool expanded = st && st->share_tab == TR_TAB_DIRECT && st->direct_enabled;
    if (collapsed) return 40.0 + 2.0 * TR_CARD_PAD;
    /* Tailscale: 16px around the QR code. LAN: the title row plus 16px around the QR code. */
    return (expanded ? 40.0 + TR_CARD_PAD : 0.0) + TR_QR_SIZE + 2.0 * TR_CARD_PAD;
}

static double peers_content_height(size_t peer_count) {
    return peer_count ? (double)peer_count * TR_PEER_ROW_H + 2.0 * TR_PEERS_PAD_Y : (double)TR_PEERS_EMPTY_H;
}

void tr_panel_preferred_size(const tr_panel_state_t *st, int *out_w, int *out_h) {
    int h = TR_SHARE_CARD_Y + (int)share_card_height(st) + TR_PEERS_GAP +
            (int)peers_content_height(st ? st->peer_count : 0) + TR_CARD_PAD + TR_FOOTER_H;
    if (h < TR_PANEL_MIN_H) h = TR_PANEL_MIN_H;
    if (h > TR_PANEL_MAX_H) h = TR_PANEL_MAX_H;
    if (out_w) *out_w = TR_PANEL_DEFAULT_W;
    if (out_h) *out_h = h;
}

void tr_panel_compute_layout(int w, int h, const tr_panel_state_t *st, tr_layout_t *l) {
    memset(l, 0, sizeof(*l));
    l->width = w;
    l->height = h;

    double content_w = (w > TR_PANEL_MAX_W) ? (double)TR_PANEL_MAX_W : (double)w;
    double content_h = (h > TR_PANEL_MAX_H) ? (double)TR_PANEL_MAX_H : (double)h;
    double ox = floor(((double)w - content_w) * 0.5);
    double oy = floor(((double)h - content_h) * 0.5);
    if (ox < 0.0) ox = 0.0;
    if (oy < 0.0) oy = 0.0;
    l->content_x = ox;
    l->content_y = oy;
    l->content_w = content_w;
    l->content_h = content_h;

    double m = (double)TR_OUTER_MARGIN;
    double cw = content_w - 2.0 * m;

    /* 1. Fixed title bar: logo tile, name and status left | close button right */
    l->header = (tr_rect_t){ ox, oy, content_w, (double)TR_HEADER_H };
    l->logo = (tr_rect_t){ ox + m, oy + 13.0, 22.0, 22.0 };
    if (!st || !st->server_decorations) {
        l->close_btn = (tr_rect_t){ ox + content_w - 44.0, oy + 8.0, 36.0, 32.0 };
    }

    /* 2. Share section: label left, segmented Tailscale | LAN / VPN right */
    double seg_w = 178.0, seg_h = 28.0;
    double seg_x = ox + content_w - m - seg_w, seg_y = oy + 55.0;
    l->seg_track = (tr_rect_t){ seg_x, seg_y, seg_w, seg_h };
    l->tab_tailscale = (tr_rect_t){ seg_x + 3.0, seg_y + 3.0, 86.0, seg_h - 6.0 };
    l->tab_direct = (tr_rect_t){ seg_x + 89.0, seg_y + 3.0, 86.0, seg_h - 6.0 };
    l->share_title_y = oy + 58.0;

    double pad = (double)TR_CARD_PAD;
    double qr_sz = (double)TR_QR_SIZE;
    tr_rect_t card = { ox + m, oy + (double)TR_SHARE_CARD_Y, cw, share_card_height(st) };
    l->share_card = card;
    double left = card.x + pad, right = card.x + card.w - pad;

    /* Tailscale card: controls end on the bottom edge of the QR code. The QR code is dropped in
     * narrow windows, where the text needs the room. */
    if (content_w >= (double)TR_QR_MIN_W) {
        l->qr_badge = (tr_rect_t){ right - qr_sz, card.y + pad, qr_sz, qr_sz };
    }
    double ai_btn_w = (st && st->has_ai_cli) ? 122.0 : 158.0;
    tr_share_mode_t mode = st ? tr_panel_share_mode(st) : TR_SHARE_WAITING;
    l->copy_btn = (tr_rect_t){
        left, card.y + 70.0,
        mode == TR_SHARE_LINK ? 116.0 : mode == TR_SHARE_AI_FIX ? ai_btn_w : 166.0,
        (double)TR_CONTROL_H
    };

    /* LAN / VPN card: address row on the top edge of the QR code, buttons on its bottom edge */
    l->direct_toggle = (tr_rect_t){ right - 38.0, card.y + 25.0, 38.0, 22.0 };
    l->direct_port_pill = (tr_rect_t){ left + 52.0 + 114.0, card.y + 16.0, 54.0, 20.0 };
    l->direct_qr = (tr_rect_t){ right - qr_sz, card.y + 72.0, qr_sz, qr_sz };
    double addr_w = l->direct_qr.x - left - 16.0;
    if (addr_w > 220.0) addr_w = 220.0;
    if (addr_w < 120.0) addr_w = 120.0;
    l->direct_addr = (tr_rect_t){ left, l->direct_qr.y, addr_w, (double)TR_CONTROL_H };
    bool dn_ready = st && st->direct_url[0] && !st->direct_error[0];
    l->direct_copy = (tr_rect_t){
        left, l->direct_qr.y + qr_sz - (double)TR_CONTROL_H,
        dn_ready ? 116.0 : ai_btn_w, (double)TR_CONTROL_H
    };
    l->direct_rotate = (tr_rect_t){
        l->direct_copy.x + l->direct_copy.w + 8.0, l->direct_copy.y,
        (double)TR_CONTROL_H, (double)TR_CONTROL_H
    };

    /* 3. Footer */
    l->footer = (tr_rect_t){ ox, oy + content_h - (double)TR_FOOTER_H, content_w, (double)TR_FOOTER_H };

    /* 4. My devices: as high as its rows, and it scrolls once they do not fit */
    double peers_y = card.y + card.h + (double)TR_PEERS_GAP;
    l->peers_title_y = peers_y - 27.0;
    double peers_h = peers_content_height(st ? st->peer_count : 0);
    double avail_h = l->footer.y - pad - peers_y;
    if (peers_h > avail_h) peers_h = avail_h;
    if (peers_h < 0.0) peers_h = 0.0;
    l->peers_card = (tr_rect_t){ ox + m, peers_y, cw, peers_h };

    /* 5. Footer controls: version or update badge left | launch at login right */
    double footer_y = l->footer.y + 11.0;
    l->footer_version = (tr_rect_t){ ox + m - 4.0, footer_y, 88.0, 24.0 };
    double login_w = 118.0;
    l->launch_login_hit = (tr_rect_t){ ox + content_w - m - login_w, footer_y, login_w, 24.0 };
    l->launch_login_box = (tr_rect_t){ l->launch_login_hit.x, footer_y + 4.5, 15.0, 15.0 };

    if (st && st->update_sheet_open) {
        double sw = content_w - 48.0;
        if (sw > 344.0) sw = 344.0;
        if (sw < 280.0) sw = 280.0;
        double sh = 244.0;
        if (sh > content_h - 64.0) sh = content_h - 64.0;
        double sx = floor(ox + (content_w - sw) * 0.5);
        double sy = floor(oy + (content_h - sh) * 0.5);
        l->update_sheet_card = (tr_rect_t){ sx, sy, sw, sh };

        double btn_h = (double)TR_CONTROL_H;
        double now_w = 116.0;
        double later_w = 86.0;
        double btn_y = sy + sh - pad - btn_h;
        l->update_sheet_now_btn = (tr_rect_t){ sx + sw - pad - now_w, btn_y, now_w, btn_h };
        l->update_sheet_later_btn = (tr_rect_t){ l->update_sheet_now_btn.x - 6.0 - later_w, btn_y, later_w, btn_h };
    }
    if (st) tr_panel_layout_device_overlays(st, l);
}

tr_rect_t tr_panel_peer_row_rect(const tr_layout_t *l, size_t idx, double scroll_y) {
    tr_rect_t r = {
        l->peers_card.x,
        l->peers_card.y + (double)TR_PEERS_PAD_Y + (double)idx * (double)TR_PEER_ROW_H - scroll_y,
        l->peers_card.w,
        (double)TR_PEER_ROW_H
    };
    return r;
}

tr_rect_t tr_panel_peer_hover_rect(const tr_rect_t *row) {
    /* Two rows share the 6px gap, the first and last one get the other half from the card padding. */
    double half = (double)TR_PEER_HOVER_GAP * 0.5;
    return (tr_rect_t){ row->x + TR_PEER_HOVER_GAP, row->y + half,
                        row->w - 2.0 * TR_PEER_HOVER_GAP, row->h - 2.0 * half };
}

tr_rect_t tr_panel_peer_action_btn_rect(const tr_rect_t *row) {
    return (tr_rect_t){ row->x + row->w - (double)TR_CARD_PAD - (double)TR_PEER_ACTION_W,
                        row->y + (row->h - (double)TR_CONTROL_H) * 0.5,
                        (double)TR_PEER_ACTION_W, (double)TR_CONTROL_H };
}

tr_rect_t tr_panel_peer_more_btn_rect(const tr_rect_t *row, bool has_action) {
    double sz = (double)TR_PEER_MORE_W;
    double right = has_action ? tr_panel_peer_action_btn_rect(row).x - 4.0
                              : row->x + row->w - (double)TR_CARD_PAD;
    return (tr_rect_t){ right - sz, row->y + (row->h - sz) * 0.5, sz, sz };
}

tr_rect_t tr_panel_peer_name_hit_rect(const tr_rect_t *row, const tr_rect_t *btn) {
    double x = row->x + (double)TR_PEER_TEXT_X;
    double w = btn->x - x - 8.0;
    if (w < 40.0) w = 40.0;
    tr_rect_t r = { x, row->y + 10.0, w, 20.0 };
    return r;
}

double tr_panel_max_peers_scroll(const tr_layout_t *l, size_t peer_count) {
    double content_h = peer_count ? peers_content_height(peer_count) : 0.0;
    double avail_h = l->peers_card.h;
    return (content_h > avail_h) ? (content_h - avail_h) : 0.0;
}

tr_hit_t tr_panel_hit_test(const tr_layout_t *l, const tr_panel_state_t *st,
                           double scroll_y, double x, double y) {
    tr_hit_t h = { TR_HIT_NONE, -1 };

    if (x < 0.0 || y < 0.0 || x > (double)l->width || y > (double)l->height) {
        return h;
    }

    if (st->update_sheet_open) {
        if (tr_panel_rect_contains(l->update_sheet_now_btn, x, y)) {
            h.kind = TR_HIT_UPDATE_SHEET_NOW;
            return h;
        }
        if (tr_panel_rect_contains(l->update_sheet_later_btn, x, y)) {
            h.kind = TR_HIT_UPDATE_SHEET_LATER;
            return h;
        }
        if (tr_panel_rect_contains(l->update_sheet_card, x, y)) {
            h.kind = TR_HIT_UPDATE_SHEET_CARD;
            return h;
        }
        h.kind = TR_HIT_UPDATE_SHEET_BACKDROP;
        return h;
    }

    if (tr_panel_hit_device_overlays(l, st, x, y, &h)) return h;

    if (!st->server_decorations && l->close_btn.w > 0.0 && tr_panel_rect_contains(l->close_btn, x, y)) {
        h.kind = TR_HIT_CLOSE_BTN;
        return h;
    }
    if (tr_panel_rect_contains(l->tab_tailscale, x, y)) {
        h.kind = TR_HIT_TAB_TAILSCALE;
        return h;
    }
    if (tr_panel_rect_contains(l->tab_direct, x, y)) {
        h.kind = TR_HIT_TAB_DIRECT;
        return h;
    }
    if (!st->server_decorations && tr_panel_rect_contains(l->header, x, y)) {
        h.kind = TR_HIT_HEADER_DRAG;
        return h;
    }

    if (st->share_tab == TR_TAB_TAILSCALE) {
        tr_share_mode_t mode = tr_panel_share_mode(st);
        if (tr_panel_rect_contains(l->copy_btn, x, y)) {
            if (mode == TR_SHARE_LINK) h.kind = TR_HIT_COPY_BTN;
            else if (mode == TR_SHARE_AI_FIX) h.kind = TR_HIT_AI_FIX;
            else if (mode == TR_SHARE_TS_ACTION && !st->ts_turning_on) h.kind = TR_HIT_TS_ACTION;
            return h;
        }
        if (mode == TR_SHARE_LINK && st->qr_valid && l->qr_badge.w > 0.0 && tr_panel_rect_contains(l->qr_badge, x, y)) {
            h.kind = TR_HIT_QR_BADGE;
            return h;
        }
    } else {
        if (tr_panel_rect_contains(l->direct_toggle, x, y)) {
            h.kind = TR_HIT_DIRECT_TOGGLE;
            return h;
        }
        if (tr_panel_rect_contains(l->direct_port_pill, x, y)) {
            h.kind = TR_HIT_DIRECT_PORT;
            return h;
        }
        if (st->direct_enabled) {
            if (st->direct_addr_count > 1 && tr_panel_rect_contains(l->direct_addr, x, y)) {
                h.kind = TR_HIT_DIRECT_ADDR;
                return h;
            }
            if (tr_panel_rect_contains(l->direct_copy, x, y)) {
                bool dn_ready = (st->direct_url[0] != '\0' && st->direct_error[0] == '\0');
                h.kind = dn_ready ? TR_HIT_DIRECT_COPY : TR_HIT_AI_FIX;
                return h;
            }
            if (tr_panel_rect_contains(l->direct_rotate, x, y)) {
                h.kind = TR_HIT_DIRECT_ROTATE;
                return h;
            }
            if (st->direct_qr_valid && tr_panel_rect_contains(l->direct_qr, x, y)) {
                h.kind = TR_HIT_DIRECT_QR;
                return h;
            }
        }
    }

    if (tr_panel_rect_contains(l->footer_version, x, y)) {
        h.kind = (st->update_available && st->update_latest[0])
                     ? TR_HIT_FOOTER_UPDATE
                     : TR_HIT_FOOTER_VERSION;
        return h;
    }
    if (tr_panel_rect_contains(l->launch_login_hit, x, y)) {
        h.kind = TR_HIT_LAUNCH_LOGIN;
        return h;
    }

    if (tr_panel_rect_contains(l->peers_card, x, y)) {
        for (size_t i = 0; i < st->peer_count; ++i) {
            tr_rect_t row = tr_panel_peer_row_rect(l, i, scroll_y);
            if (tr_panel_rect_contains(tr_panel_peer_hover_rect(&row), x, y)) {
                bool has_action = st->peers[i].online || st->peers[i].can_wake;
                tr_rect_t btn = tr_panel_peer_action_btn_rect(&row);
                tr_rect_t more = tr_panel_peer_more_btn_rect(&row, has_action);
                tr_rect_t name_r = tr_panel_peer_name_hit_rect(&row, &more);
                if (!has_action) {
                    size_t nlen = tr_utf8_count(tr_panel_peer_label(st, &st->peers[i]));
                    double est_w = (double)nlen * 8.5 + 8.0;
                    if (est_w < 24.0) est_w = 24.0;
                    if (est_w < name_r.w) name_r.w = est_w;
                }
                h.peer_index = (int)i;
                if (has_action && tr_panel_rect_contains(btn, x, y)) {
                    h.kind = TR_HIT_PEER_ACTION;
                } else if (tr_panel_rect_contains(more, x, y)) {
                    h.kind = TR_HIT_PEER_MORE;
                } else if (st->peers[i].url[0] && tr_panel_rect_contains(name_r, x, y)) {
                    h.kind = TR_HIT_PEER_NAME;
                } else {
                    h.kind = TR_HIT_PEER_ROW;
                }
                return h;
            }
        }
    }
    return h;
}
