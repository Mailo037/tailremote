#include "tr_panel_icons.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

void tr_panel_render(const tr_gfx_t *g, cairo_t *cr, double scale_x, double scale_y,
                     tr_layout_t *l, const tr_palette_t *pal,
                     const tr_panel_state_t *st, double scroll_y,
                     tr_hit_t hovered, tr_hit_t pressed, int64_t now_ms) {
    const tr_text_style_t f_brand   = { "Inter, Sans", 14.0, TR_PANGO_WEIGHT_SEMIBOLD, TR_PANGO_ALIGN_LEFT, TR_PANGO_ELLIPSIZE_END };
    const tr_text_style_t f_tab_sel = { "Inter, Sans", 12.0, TR_PANGO_WEIGHT_SEMIBOLD, TR_PANGO_ALIGN_CENTER, TR_PANGO_ELLIPSIZE_END };
    const tr_text_style_t f_tab     = { "Inter, Sans", 12.0, TR_PANGO_WEIGHT_MEDIUM, TR_PANGO_ALIGN_CENTER, TR_PANGO_ELLIPSIZE_END };
    const tr_text_style_t f_section = { "Inter, Sans", 13.0, TR_PANGO_WEIGHT_MEDIUM, TR_PANGO_ALIGN_LEFT, TR_PANGO_ELLIPSIZE_END };
    const tr_text_style_t f_host    = { "Inter, Sans", 15.0, TR_PANGO_WEIGHT_SEMIBOLD, TR_PANGO_ALIGN_LEFT, TR_PANGO_ELLIPSIZE_END };
    const tr_text_style_t f_hint    = { "Inter, Sans", 12.5, TR_PANGO_WEIGHT_NORMAL, TR_PANGO_ALIGN_LEFT, TR_PANGO_ELLIPSIZE_END };
    const tr_text_style_t f_small   = { "Inter, Sans", 12.0, TR_PANGO_WEIGHT_NORMAL, TR_PANGO_ALIGN_LEFT, TR_PANGO_ELLIPSIZE_END };
    const tr_text_style_t f_port    = { "Inter, Sans", 12.0, TR_PANGO_WEIGHT_NORMAL, TR_PANGO_ALIGN_CENTER, TR_PANGO_ELLIPSIZE_END };
    const tr_text_style_t f_addr    = { "Inter, Sans", 13.0, TR_PANGO_WEIGHT_NORMAL, TR_PANGO_ALIGN_LEFT, TR_PANGO_ELLIPSIZE_MIDDLE };
    const tr_text_style_t f_btn     = { "Inter, Sans", 13.0, TR_PANGO_WEIGHT_SEMIBOLD, TR_PANGO_ALIGN_LEFT, TR_PANGO_ELLIPSIZE_END };
    const tr_text_style_t f_pill    = { "Inter, Sans", 12.0, TR_PANGO_WEIGHT_MEDIUM, TR_PANGO_ALIGN_LEFT, TR_PANGO_ELLIPSIZE_END };
    const tr_text_style_t f_peer    = { "Inter, Sans", 14.0, TR_PANGO_WEIGHT_SEMIBOLD, TR_PANGO_ALIGN_LEFT, TR_PANGO_ELLIPSIZE_END };
    const tr_text_style_t f_sub     = { "Inter, Sans", 12.0, TR_PANGO_WEIGHT_NORMAL, TR_PANGO_ALIGN_LEFT, TR_PANGO_ELLIPSIZE_END };
    const tr_text_style_t f_pbtn    = { "Inter, Sans", 13.0, TR_PANGO_WEIGHT_SEMIBOLD, TR_PANGO_ALIGN_CENTER, TR_PANGO_ELLIPSIZE_END };
    const tr_text_style_t f_ver     = { "JetBrains Mono, Monospace", 11.5, TR_PANGO_WEIGHT_NORMAL, TR_PANGO_ALIGN_LEFT, TR_PANGO_ELLIPSIZE_END };
    const tr_text_style_t f_footer  = { "Inter, Sans", 13.0, TR_PANGO_WEIGHT_NORMAL, TR_PANGO_ALIGN_LEFT, TR_PANGO_ELLIPSIZE_END };

    g->save(cr);
    g->scale(cr, scale_x, scale_y);

    int shadow_pad = st ? st->shadow_pad : 0;
    if (shadow_pad > 0) {
        tr_panel_draw_window_shadow(g, cr, (double)shadow_pad, (double)shadow_pad,
                                    (double)l->width, (double)l->height,
                                    (double)TR_CARD_RADIUS, pal);
        g->translate(cr, (double)shadow_pad, (double)shadow_pad);
        g->save(cr);
        tr_panel_path_rounded_rect(g, cr, 0.0, 0.0, (double)l->width, (double)l->height,
                                   (double)TR_CARD_RADIUS);
        g->clip(cr);
    }

    /* 1. Window background */
    tr_panel_set_color(g, cr, pal->bg);
    g->rectangle(cr, 0, 0, (double)l->width, (double)l->height);
    g->fill(cr);

    /* 2. Title bar: logo tile, name and quiet status left | close button right */
    tr_panel_draw_logo(g, cr, l->logo, pal);
    {
        char status_txt[48];
        tr_title_status_t status = tr_panel_title_status(st, status_txt, sizeof(status_txt));
        double brand_x = l->logo.x + l->logo.w + 8.0, brand_w = 0.0, brand_h = 0.0;
        tr_panel_measure_text(g, cr, "TailRemote", &f_brand, 0.0, &brand_w, &brand_h);
        tr_panel_draw_text_box(g, cr, "TailRemote", brand_x, l->header.y, brand_w + 4.0, l->header.h,
                               &f_brand, pal->fg);
        double status_x = brand_x + brand_w + 14.0;
        double status_right = l->close_btn.w > 0.0 ? l->close_btn.x - 8.0
                                                   : l->content_x + l->content_w - (double)TR_OUTER_MARGIN;
        bool connected = (status == TR_TITLE_CONNECTED);
        tr_rgba_t dot_col = connected                 ? pal->accent_icon
                          : status == TR_TITLE_READY  ? pal->fg
                                                      : pal->fg_muted;
        tr_panel_draw_circle_dot(g, cr, status_x + 4.0, l->header.y + l->header.h * 0.5, 3.2, dot_col);
        tr_panel_draw_text_box(g, cr, status_txt, status_x + 14.0, l->header.y,
                               status_right - status_x - 14.0, l->header.h, &f_small,
                               connected ? pal->fg : pal->fg_muted);
    }
    if (l->close_btn.w > 0.0) {
        bool close_hot = (hovered.kind == TR_HIT_CLOSE_BTN);
        if (close_hot) {
            tr_panel_fill_stroke_rounded_rect(g, cr, l->close_btn.x + 1.0, l->close_btn.y + 1.0,
                                              l->close_btn.w - 2.0, l->close_btn.h - 2.0,
                                              (double)TR_SMALL_RADIUS, pal->destructive, pal->destructive, 0.0);
        }
        tr_panel_draw_icon_close(g, cr, l->close_btn.x + l->close_btn.w * 0.5,
                                 l->close_btn.y + l->close_btn.h * 0.5,
                                 close_hot ? tr_panel_pick_wcag_button_fg(pal->destructive) : pal->fg_muted);
    }

    /* 3. Share section header with the segmented Tailscale | LAN / VPN control */
    tr_panel_draw_text_box(g, cr, "Share this PC", l->content_x + (double)TR_OUTER_MARGIN + 2.0,
                           l->share_title_y, l->seg_track.x - l->content_x - (double)TR_OUTER_MARGIN - 10.0,
                           22.0, &f_section, pal->fg_muted);
    tr_panel_fill_stroke_rounded_rect(g, cr, l->seg_track.x, l->seg_track.y, l->seg_track.w, l->seg_track.h,
                                      (double)TR_BTN_RADIUS, pal->seg_track, pal->seg_track, 0.0);
    for (int t = 0; t < 2; ++t) {
        bool is_ts = (t == 0);
        bool selected = is_ts ? (st->share_tab == TR_TAB_TAILSCALE) : (st->share_tab == TR_TAB_DIRECT);
        tr_rect_t tr = is_ts ? l->tab_tailscale : l->tab_direct;
        bool hot = (hovered.kind == (is_ts ? TR_HIT_TAB_TAILSCALE : TR_HIT_TAB_DIRECT));
        if (selected || hot) {
            tr_rgba_t fill = selected ? pal->seg_active : pal->is_light ? pal->btn_secondary_hover : pal->btn_secondary;
            tr_panel_fill_stroke_rounded_rect(g, cr, tr.x, tr.y, tr.w, tr.h, (double)TR_SMALL_RADIUS, fill, fill, 0.0);
        }
        tr_panel_draw_text_box(g, cr, is_ts ? "Tailscale" : "LAN / VPN", tr.x, tr.y, tr.w, tr.h,
                               selected ? &f_tab_sel : &f_tab, selected ? pal->fg : pal->fg_muted);
    }

    /* 4. Share card: 40px icon tile, text column 52px from its left edge */
    tr_panel_draw_card(g, cr, l->share_card, pal);
    const double tile_x0 = l->share_card.x + (double)TR_CARD_PAD, tile_y0 = l->share_card.y + (double)TR_CARD_PAD;
    const double text_x0 = tile_x0 + 52.0;
    tr_panel_fill_stroke_rounded_rect(g, cr, tile_x0, tile_y0, 40.0, 40.0, (double)TR_BTN_RADIUS,
                                      pal->btn_secondary, pal->btn_secondary, 0.0);

    if (st->share_tab == TR_TAB_TAILSCALE) {
        tr_share_mode_t mode = tr_panel_share_mode(st);
        bool show_qr = (mode == TR_SHARE_LINK && st->qr_valid && l->qr_badge.w > 0.0);
        tr_panel_draw_icon(g, cr, TR_ICON_DESKTOP, tile_x0 + 20.0, tile_y0 + 20.0, 21.0,
                           mode == TR_SHARE_TS_ACTION ? pal->fg_muted : pal->fg, pal);

        /* Name followed by the Tailscale state; a long name is shortened first. */
        double text_right = show_qr ? l->qr_badge.x - 14.0
                                    : l->share_card.x + l->share_card.w - (double)TR_CARD_PAD;
        double text_w = text_right - text_x0;
        const char *state = tr_panel_ts_state_label(st);
        double state_w = 0.0, name_w = 0.0, th = 0.0;
        if (state[0]) {
            tr_panel_measure_text(g, cr, state, &f_small, 0.0, &state_w, &th);
            state_w += 11.0 + 2.0;
        }
        tr_panel_measure_text(g, cr, st->hostname, &f_host, 0.0, &name_w, &th);
        double name_max = state[0] ? text_w - state_w - 12.0 : text_w;
        if (name_max < 40.0) name_max = 40.0;
        if (name_w > name_max) name_w = name_max;
        tr_panel_draw_text_box(g, cr, st->hostname, text_x0, l->share_card.y + 15.0,
                               name_w + 1.0, 22.0, &f_host, pal->fg);
        if (state[0]) {
            double sx = text_x0 + name_w + 12.0;
            tr_panel_draw_circle_dot(g, cr, sx + 3.0, l->share_card.y + 27.0, 3.0,
                                     tr_panel_ts_is_on(st) ? pal->fg : pal->fg_muted);
            tr_panel_draw_text_box(g, cr, state, sx + 11.0, l->share_card.y + 16.0,
                                   text_right - sx - 11.0, 22.0, &f_small, pal->fg_muted);
        }

        bool warn = false;
        const char *hint_txt = tr_panel_share_hint(st, &warn);
        tr_panel_draw_text_box(g, cr, hint_txt, text_x0, l->share_card.y + 37.0,
                               text_w, 18.0, &f_hint, warn ? pal->warning : pal->fg_muted);

        if (mode == TR_SHARE_TS_ACTION || mode == TR_SHARE_WAITING) {
            l->copy_btn.w = tr_panel_draw_ts_btn(g, cr, l->copy_btn, &f_btn, pal, st,
                                                 hovered.kind == TR_HIT_TS_ACTION, pressed.kind == TR_HIT_TS_ACTION);
        } else {
            bool ready = (mode == TR_SHARE_LINK);
            tr_hit_kind_t btn_hit = ready ? TR_HIT_COPY_BTN : TR_HIT_AI_FIX;
            tr_panel_draw_share_action_btn(g, cr, l->copy_btn, &f_btn, pal, ready,
                                           ready && (now_ms < st->copied_until_ms),
                                           st->has_ai_cli, hovered.kind == btn_hit, pressed.kind == btn_hit);
        }
        if (show_qr) {
            tr_panel_draw_qr_badge(g, cr, l->qr_badge, st->qr_buf, st->qr_valid,
                                   hovered.kind == TR_HIT_QR_BADGE, pal);
        }
    } else {
        tr_panel_draw_icon_network(g, cr, tile_x0 + 20.0, tile_y0 + 20.0,
                                   st->direct_enabled ? pal->fg : pal->fg_muted, pal);
        double title_tw = 0.0, title_th = 0.0;
        tr_panel_measure_text(g, cr, "Direct Network", &f_host, 180.0, &title_tw, &title_th);
        tr_panel_draw_text_box(g, cr, "Direct Network", text_x0, l->share_card.y + 15.0,
                               title_tw + 4.0, 22.0, &f_host, pal->fg);
        {
            /* Quiet text next to the title; the surface only appears on hover and while editing. */
            char port_txt[20];
            if (st->port_editing) {
                snprintf(port_txt, sizeof(port_txt), ":%s|", st->port_buf);
            } else {
                snprintf(port_txt, sizeof(port_txt), ":%u",
                         (unsigned)(st->direct_port ? st->direct_port : TR_DIRECT_DEFAULT_PORT));
            }
            double ptw = 0.0, pth = 0.0;
            tr_panel_measure_text(g, cr, port_txt, &f_port, 72.0, &ptw, &pth);
            double pw = ptw + 14.0;
            if (st->port_editing && pw < 62.0) pw = 62.0;
            double px = text_x0 + title_tw + 6.0;
            double py = l->share_card.y + 17.0;
            double max_pw = l->direct_toggle.x - px - 8.0;
            if (max_pw > 36.0 && pw > max_pw) pw = max_pw;
            l->direct_port_pill = (tr_rect_t){ px, py, pw, 20.0 };
            bool port_hot = (hovered.kind == TR_HIT_DIRECT_PORT);
            if (st->port_editing || port_hot) {
                tr_rgba_t pbg = st->port_editing ? pal->bg : pal->btn_secondary;
                tr_panel_fill_stroke_rounded_rect(g, cr, px, py, pw, 20.0, (double)TR_SMALL_RADIUS, pbg, pbg, 0.0);
            }
            tr_panel_draw_text_box(g, cr, port_txt, px, py, pw, 20.0, &f_port,
                                   st->port_editing && st->port_err ? pal->warning
                                   : st->port_editing || port_hot   ? pal->fg
                                                                    : pal->fg_muted);
        }

        const char *dsub = st->direct_error[0] ? "Direct Network needs attention"
            : st->direct_enabled
            ? "Accessible on your local network or VPN"
            : "Share over LAN or VPN without Tailscale";
        double sub_w = l->direct_toggle.x - text_x0 - 12.0;
        tr_panel_draw_text_box(g, cr, dsub, text_x0, l->share_card.y + 37.0,
                               sub_w, 18.0, &f_hint, st->direct_error[0] ? pal->warning : pal->fg_muted);
        tr_panel_draw_toggle_switch(g, cr, l->direct_toggle, st->direct_enabled,
                                    hovered.kind == TR_HIT_DIRECT_TOGGLE, pal);

        if (st->direct_enabled) {
            if (st->direct_addr_count > 0) {
                bool addr_hot = (st->direct_addr_count > 1 && hovered.kind == TR_HIT_DIRECT_ADDR);
                tr_rgba_t abg = addr_hot ? pal->btn_secondary_hover : pal->btn_secondary;
                tr_panel_fill_stroke_rounded_rect(g, cr, l->direct_addr.x, l->direct_addr.y,
                                                  l->direct_addr.w, l->direct_addr.h, (double)TR_BTN_RADIUS,
                                                  abg, abg, 0.0);
                const char *ip = st->direct_addrs[st->direct_addr_index];
                tr_panel_draw_text_box(g, cr, ip, l->direct_addr.x + 10.0, l->direct_addr.y,
                                       l->direct_addr.w - 34.0, l->direct_addr.h, &f_addr, pal->fg);
                if (st->direct_addr_count > 1) {
                    tr_panel_draw_icon_chevron_down(g, cr, l->direct_addr.x + l->direct_addr.w - 14.0,
                                                    l->direct_addr.y + l->direct_addr.h * 0.5, pal->fg_muted);
                }
            } else {
                tr_panel_draw_text_box(g, cr, "No active network connection",
                                       l->direct_addr.x, l->direct_addr.y,
                                       l->direct_addr.w, l->direct_addr.h, &f_hint, pal->fg_muted);
            }

            /* Copy link (or Fix with AI when Direct Network has an error / no URL) */
            bool has_durl = (st->direct_url[0] != '\0' && st->direct_error[0] == '\0');
            tr_hit_kind_t dhit = has_durl ? TR_HIT_DIRECT_COPY : TR_HIT_AI_FIX;
            tr_panel_draw_share_action_btn(g, cr, l->direct_copy, &f_btn, pal, has_durl,
                                           has_durl && (now_ms < st->direct_copied_until_ms),
                                           st->has_ai_cli, hovered.kind == dhit, pressed.kind == dhit);

            /* Rotating the token makes old links useless, so the icon turns red on hover. */
            bool rot_hot = (hovered.kind == TR_HIT_DIRECT_ROTATE);
            tr_panel_draw_secondary_btn(g, cr, l->direct_rotate, "", false, rot_hot,
                                        pressed.kind == TR_HIT_DIRECT_ROTATE, &f_btn, pal);
            tr_panel_draw_icon_refresh(g, cr, l->direct_rotate.x + l->direct_rotate.w * 0.5,
                                       l->direct_rotate.y + l->direct_rotate.h * 0.5,
                                       rot_hot ? pal->destructive : pal->fg);
            if (st->direct_qr_valid) {
                tr_panel_draw_qr_badge(g, cr, l->direct_qr, st->direct_qr_buf, st->direct_qr_valid,
                                       hovered.kind == TR_HIT_DIRECT_QR, pal);
            }
        }
    }

    /* 5. My Devices section header */
    tr_panel_draw_text_box(g, cr, "My devices", l->content_x + (double)TR_OUTER_MARGIN + 2.0, l->peers_title_y,
                           180.0, 22.0, &f_section, pal->fg_muted);

    /* 6. Peers Card */
    tr_panel_draw_card(g, cr, l->peers_card, pal);

    g->save(cr);
    tr_panel_path_rounded_rect(g, cr, l->peers_card.x, l->peers_card.y, l->peers_card.w, l->peers_card.h,
                               (double)TR_CARD_RADIUS);
    g->clip(cr);

    if (st->peer_count == 0) {
        tr_text_style_t f_empty = f_hint;
        f_empty.align = TR_PANGO_ALIGN_CENTER;
        tr_panel_draw_text_box(g, cr,
                               st->peers_scanning ? "Looking for devices…" : "No other TailRemote devices yet",
                               l->peers_card.x + 16.0, l->peers_card.y + l->peers_card.h * 0.5 - 12.0,
                               l->peers_card.w - 32.0, 24.0, &f_empty, pal->fg_muted);
    } else {
        for (size_t i = 0; i < st->peer_count; ++i) {
            const tr_panel_peer_t *peer = &st->peers[i];
            tr_rect_t row = tr_panel_peer_row_rect(l, i, scroll_y);
            if (row.y + row.h < l->peers_card.y || row.y > l->peers_card.y + l->peers_card.h) {
                continue;
            }

            bool row_hot = ((hovered.kind == TR_HIT_PEER_ROW ||
                             hovered.kind == TR_HIT_PEER_NAME ||
                             hovered.kind == TR_HIT_PEER_MORE ||
                             hovered.kind == TR_HIT_PEER_ACTION) &&
                            hovered.peer_index == (int)i);
            tr_palette_t row_pal = *pal;
            if (row_hot) {
                /* One step up, so the tile and the button stay visible on the hover surface. */
                row_pal.btn_secondary = pal->btn_secondary_hover;
                tr_rect_t hr = tr_panel_peer_hover_rect(&row);
                tr_panel_fill_stroke_rounded_rect(g, cr, hr.x, hr.y, hr.w, hr.h, (double)TR_BTN_RADIUS,
                                                  pal->hover, pal->hover, 0.0);
            }

            /* 34px icon tile, lined up with the tile of the share card */
            tr_panel_draw_peer_tile(g, cr, st, peer, row.x + (double)TR_CARD_PAD,
                                    row.y + (row.h - 34.0) * 0.5, 34.0, &row_pal);

            bool has_action = peer->online || peer->can_wake;
            tr_rect_t btn = tr_panel_peer_action_btn_rect(&row);
            bool btn_hot = (has_action && hovered.kind == TR_HIT_PEER_ACTION && hovered.peer_index == (int)i);
            bool btn_prs = (has_action && pressed.kind == TR_HIT_PEER_ACTION && pressed.peer_index == (int)i);

            tr_rect_t more = tr_panel_peer_more_btn_rect(&row, has_action);
            bool more_hot = (hovered.kind == TR_HIT_PEER_MORE && hovered.peer_index == (int)i);
            if (more_hot) {
                tr_panel_fill_stroke_rounded_rect(g, cr, more.x, more.y, more.w, more.h, (double)TR_BTN_RADIUS,
                                                  pal->btn_secondary_hover, pal->fg, 0.0);
            }
            tr_panel_draw_icon_more(g, cr, more.x + more.w * 0.5, more.y + more.h * 0.5,
                                    more_hot ? pal->fg : pal->fg_muted);

            double text_x = row.x + (double)TR_PEER_TEXT_X;
            double text_w = more.x - text_x - 8.0;
            tr_panel_draw_text_box(g, cr, tr_panel_peer_label(st, peer), text_x, row.y + 10.0, text_w, 21.0,
                                   &f_peer, pal->fg);

            bool peer_copied = (now_ms < peer->copied_until_ms);
            bool has_wake_fb = (!peer->online && peer->wake_feedback[0] && now_ms < peer->wake_feedback_until_ms);

            if (peer_copied) {
                tr_panel_draw_dot_label(g, cr, text_x, row.y + 31.0, text_w,
                                        pal->good, pal->good, "Copied", &f_sub);
            } else if (has_wake_fb) {
                tr_rgba_t fb_col = peer->wake_feedback_is_err ? pal->warning : pal->good;
                tr_panel_draw_dot_label(g, cr, text_x, row.y + 31.0, text_w,
                                        fb_col, fb_col, peer->wake_feedback, &f_sub);
            } else if (peer->incoming) {
                tr_panel_draw_dot_label(g, cr, text_x, row.y + 31.0, text_w,
                                        pal->accent_icon, pal->fg_muted, "Controlling this PC", &f_sub);
            } else if (peer->online) {
                int bars = 3;
                if (peer->latency_ms >= 0) {
                    bars = (peer->latency_ms < 60) ? 3 : (peer->latency_ms < 150 ? 2 : 1);
                } else if (peer->is_relayed) {
                    bars = 2;
                }
                tr_rgba_t bar_col = peer->is_relayed ? pal->warning : pal->good;
                tr_panel_draw_signal_bars(g, cr, text_x, row.y + 45.0, bars,
                                          bar_col, tr_panel_rgba_with_alpha(pal->fg, 0.18));

                char sub[96];
                if (peer->latency_ms >= 0 && peer->is_relayed && peer->relay[0]) {
                    snprintf(sub, sizeof(sub), "%d ms · DERP (%s)", peer->latency_ms, peer->relay);
                } else if (peer->latency_ms >= 0) {
                    snprintf(sub, sizeof(sub), "%d ms", peer->latency_ms);
                } else if (peer->is_relayed && peer->relay[0]) {
                    snprintf(sub, sizeof(sub), "DERP (%s)", peer->relay);
                } else {
                    snprintf(sub, sizeof(sub), "Online");
                }
                double sub_x = text_x + 15.0;
                double sub_avail = text_w - 15.0;
                if (peer->is_relayed) {
                    double stw = 0.0, sth = 0.0;
                    double max_sw = sub_avail - 16.0;
                    if (max_sw < 30.0) max_sw = 30.0;
                    tr_panel_measure_text(g, cr, sub, &f_sub, max_sw, &stw, &sth);
                    tr_panel_draw_text_box(g, cr, sub, sub_x, row.y + 31.0, max_sw, 18.0, &f_sub, pal->warning);
                    tr_panel_draw_icon_question_circle(g, cr, sub_x + stw + 9.0, row.y + 40.0, pal->warning);
                } else {
                    tr_panel_draw_text_box(g, cr, sub, sub_x, row.y + 31.0, sub_avail, 18.0,
                                           &f_sub, pal->fg_secondary);
                }
            } else {
                char off_sub[64];
                if (peer->last_seen_epoch > 0) {
                    int64_t now_sec = (int64_t)time(NULL);
                    int64_t elapsed = now_sec > peer->last_seen_epoch ? (now_sec - peer->last_seen_epoch) : 0;
                    if (elapsed < 60) {
                        snprintf(off_sub, sizeof(off_sub), "Offline · just now");
                    } else if (elapsed < 3600) {
                        snprintf(off_sub, sizeof(off_sub), "Offline · %lldm ago", (long long)(elapsed / 60));
                    } else if (elapsed < 86400) {
                        snprintf(off_sub, sizeof(off_sub), "Offline · %lldh ago", (long long)(elapsed / 3600));
                    } else {
                        snprintf(off_sub, sizeof(off_sub), "Offline · %lldd ago", (long long)(elapsed / 86400));
                    }
                } else {
                    snprintf(off_sub, sizeof(off_sub), "Offline");
                }
                tr_panel_draw_dot_label(g, cr, text_x, row.y + 31.0, text_w,
                                        pal->fg_muted, pal->fg_muted, off_sub, &f_sub);
            }

            if (peer->online) {
                bool connecting = (now_ms < peer->connecting_until_ms);
                const char *plabel = connecting ? "Connecting..." : tr_panel_peer_action_label(peer);
                tr_panel_draw_secondary_btn(g, cr, btn, plabel, connecting, btn_hot, btn_prs, &f_pbtn, &row_pal);
            } else if (peer->can_wake) {
                bool waking = (now_ms < peer->waking_until_ms);
                tr_panel_draw_secondary_btn(g, cr, btn, waking ? "Waking..." : "Wake",
                                            waking, btn_hot, btn_prs, &f_pbtn, &row_pal);
            }
        }

        /* Subtle overlay scroll indicator if list overflows */
        double max_sc = tr_panel_max_peers_scroll(l, st->peer_count);
        if (max_sc > 0.5) {
            double total_h = max_sc + l->peers_card.h;
            double thumb_h = (l->peers_card.h / total_h) * (l->peers_card.h - 12.0);
            if (thumb_h < 24.0) thumb_h = 24.0;
            double frac = scroll_y / max_sc;
            double thumb_y = l->peers_card.y + 6.0 + frac * (l->peers_card.h - 12.0 - thumb_h);
            tr_panel_path_rounded_rect(g, cr, l->peers_card.x + l->peers_card.w - 5.5, thumb_y, 3.5, thumb_h, 1.75);
            tr_panel_set_color(g, cr, tr_panel_rgba_with_alpha(pal->fg, 0.24));
            g->fill(cr);
        }
    }
    g->restore(cr);

    /* 7. Footer: version or update badge left | launch at login right */
    {
        bool login_hot = (hovered.kind == TR_HIT_LAUNCH_LOGIN);
        double login_tw = 0.0, login_th = 0.0;
        tr_panel_measure_text(g, cr, "Launch at login", &f_footer, 200.0, &login_tw, &login_th);
        double right_edge = l->content_x + l->content_w - (double)TR_OUTER_MARGIN;
        double label_x = right_edge - login_tw;
        l->launch_login_box.x = floor(label_x - 8.0 - l->launch_login_box.w);
        l->launch_login_hit.x = l->launch_login_box.x;
        l->launch_login_hit.w = right_edge - l->launch_login_hit.x;
        tr_panel_draw_checkbox(g, cr, l->launch_login_box, st->launch_at_login, login_hot, pal);
        tr_panel_draw_text_box(g, cr, "Launch at login",
                               label_x, l->launch_login_hit.y,
                               login_tw + 2.0, l->launch_login_hit.h,
                               &f_footer, login_hot ? pal->fg : pal->fg_secondary);

        if (st->update_available && st->update_latest[0]) {
            bool upd_hot = (hovered.kind == TR_HIT_FOOTER_UPDATE);
            bool upd_prs = (pressed.kind == TR_HIT_FOOTER_UPDATE);
            char ulabel[72];
            snprintf(ulabel, sizeof(ulabel), "v%s", st->update_latest);
            double utw = 0.0, uth = 0.0;
            double max_uw = l->launch_login_box.x - (l->content_x + (double)TR_OUTER_MARGIN) - 12.0;
            if (max_uw < 64.0) max_uw = 64.0;
            tr_panel_measure_text(g, cr, ulabel, &f_pill, max_uw - 30.0, &utw, &uth);
            double up_w = utw + 34.0;
            if (up_w > max_uw) up_w = max_uw;
            double up_h = 24.0;
            double up_x = l->footer_version.x;
            double up_y = l->footer_version.y;
            l->footer_version.w = up_w;
            if (upd_hot || upd_prs) {
                tr_panel_fill_stroke_rounded_rect(g, cr, up_x, up_y, up_w, up_h, (double)TR_SMALL_RADIUS,
                                                  pal->btn_secondary, pal->fg, 0.0);
            }
            tr_panel_draw_icon_update_arrow(g, cr, up_x + 13.0, up_y + up_h * 0.5, 7.0,
                                            upd_hot ? pal->accent_hover : pal->accent, pal->accent_fg);
            tr_panel_draw_text_box(g, cr, ulabel, up_x + 26.0, up_y, up_w - 28.0, up_h,
                                   &f_pill, pal->fg);
        } else {
            bool ver_hot = (hovered.kind == TR_HIT_FOOTER_VERSION);
            bool ver_prs = (pressed.kind == TR_HIT_FOOTER_VERSION);
            if (ver_hot || ver_prs) {
                tr_panel_fill_stroke_rounded_rect(g, cr, l->footer_version.x, l->footer_version.y,
                                                  l->footer_version.w, l->footer_version.h,
                                                  (double)TR_SMALL_RADIUS,
                                                  ver_prs ? pal->press : pal->btn_secondary, pal->fg, 0.0);
            }
            char ver_str[72];
            snprintf(ver_str, sizeof(ver_str), "v%s", st->version[0] ? st->version : TAILREMOTE_VERSION);
            tr_panel_draw_text_box(g, cr, ver_str, l->footer_version.x + 6.0, l->footer_version.y,
                                   l->footer_version.w - 8.0, l->footer_version.h,
                                   &f_ver, ver_hot ? pal->fg : pal->fg_muted);
        }
    }

    /* 8. Device menu and editor, then toasts on top */
    tr_panel_draw_device_overlays(g, cr, l, pal, st, hovered, pressed);
    if (st->toast_text[0] && now_ms < st->toast_until_ms) {
        double tw = 0.0, th = 0.0;
        tr_panel_measure_text(g, cr, st->toast_text, &f_pill, 280.0, &tw, &th);
        double box_w = tw + 24.0;
        double box_h = 28.0;
        double box_x = l->content_x + (l->content_w - box_w) * 0.5;
        double box_y = l->footer.y - box_h - 10.0;
        tr_panel_fill_stroke_rounded_rect(g, cr, box_x, box_y, box_w, box_h, (double)TR_BTN_RADIUS,
                                          pal->fg, tr_panel_rgba_make(0, 0, 0, 0), 0.0);
        tr_text_style_t f_toast = f_pill;
        f_toast.align = TR_PANGO_ALIGN_CENTER;
        tr_panel_draw_text_box(g, cr, st->toast_text, box_x, box_y, box_w, box_h, &f_toast, pal->bg);
    }

    /* 9. In-panel Update Available modal sheet */
    if (st->update_sheet_open) {
        tr_panel_draw_update_sheet(g, cr, l, pal, st, hovered, pressed);
    }

    if (shadow_pad > 0) g->restore(cr);
    g->restore(cr);
}
