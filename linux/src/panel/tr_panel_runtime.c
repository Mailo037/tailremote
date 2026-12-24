#include "tr_panel_image.h"
#include "tr_panel_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int tr_panel_render_preview(const tr_panel_config_t *cfg) {
    if (!cfg || !cfg->render_preview_path || !cfg->render_preview_path[0]) {
        fprintf(stderr, "Missing output path for --render-preview\n");
        return 1;
    }

    tr_gfx_t gfx;
    if (!tr_panel_gfx_load(&gfx)) {
        fprintf(stderr, "Cannot render preview: libcairo.so.2 is not installed.\n");
        return 1;
    }

    int scale = (cfg->preview_scale >= 1 && cfg->preview_scale <= 4) ? cfg->preview_scale : 2;

    tr_omarchy_theme_t theme;
    tr_panel_load_theme(cfg->theme_path, &theme);
    if (cfg->theme_path && cfg->theme_path[0] && !theme.detected) {
        fprintf(stderr, "Warning: failed to parse theme file '%s', using default dark palette.\n",
                cfg->theme_path);
    }

    const char *light_env = getenv("TAILREMOTE_PREVIEW_LIGHT");
    if (light_env && light_env[0] && light_env[0] != '0') {
        const tr_portal_appearance_t light = { .has_color_scheme = true, .color_scheme = 2 };
        tr_panel_theme_from_portal(TR_DESKTOP_GNOME, &light, &theme);
    }

    tr_palette_t pal;
    tr_panel_build_palette(&theme, &pal);

    tr_panel_state_t st;
    tr_panel_populate_preview_state(&st);
    tr_panel_apply_preview_update_sheet(&st, cfg->preview_update_sheet);
    const char *shadow_env = getenv("TAILREMOTE_PREVIEW_SHADOW");
    if (shadow_env && shadow_env[0] && shadow_env[0] != '0') {
        st.shadow_pad = TR_SHADOW_PAD;
    }

    tr_panel_apply_preview_env(&st);
    const char *image_env = getenv("TAILREMOTE_PREVIEW_IMAGE");
    if (image_env && image_env[0] && st.peer_count > 0) {
        (void)tr_device_customs_put(st.devices, tr_panel_peer_key(&st.peers[0]), "", NULL, NULL,
                                    tr_panel_image_load(&gfx, image_env));
    }
    int w = 0, h = 0;
    tr_panel_preferred_size(&st, &w, &h);
    const char *width_env = getenv("TAILREMOTE_PREVIEW_WIDTH");
    if (width_env && atoi(width_env) >= TR_PANEL_MIN_W && atoi(width_env) <= 4096) w = atoi(width_env);

    tr_layout_t layout;
    tr_panel_compute_layout(w, h, &st, &layout);
    const char *hover_env = getenv("TAILREMOTE_PREVIEW_HOVER");
    const char *menu_env = getenv("TAILREMOTE_PREVIEW_MENU");
    const char *editor_env = getenv("TAILREMOTE_PREVIEW_EDITOR");
    tr_hit_t hovered = { TR_HIT_NONE, -1 };
    if (hover_env && hover_env[0]) hovered = (tr_hit_t){ TR_HIT_PEER_ROW, atoi(hover_env) };
    if (menu_env && menu_env[0]) {
        tr_panel_open_menu_at_button(&st, &layout, atoi(menu_env), 0.0);
        hovered.kind = TR_HIT_MENU_ITEM;
    }
    if (editor_env && editor_env[0] && (size_t)atoi(editor_env) < st.peer_count) {
        tr_panel_open_editor(&st, &st.peers[atoi(editor_env)]);
        hovered.kind = TR_HIT_EDITOR_ICON;
    }
    tr_panel_compute_layout(w, h, &st, &layout);

    int surf_w = w + 2 * st.shadow_pad;
    int surf_h = h + 2 * st.shadow_pad;
    cairo_surface_t *surf = gfx.image_surface_create(TR_CAIRO_FORMAT_ARGB32, surf_w * scale, surf_h * scale);
    if (!surf) {
        tr_panel_gfx_unload(&gfx);
        fprintf(stderr, "Failed to allocate Cairo image surface.\n");
        return 1;
    }
    cairo_t *cr = gfx.create(surf);
    if (!cr) {
        gfx.surface_destroy(surf);
        tr_panel_gfx_unload(&gfx);
        return 1;
    }

    tr_hit_t none = { TR_HIT_NONE, -1 };
    tr_panel_render(&gfx, cr, (double)scale, (double)scale, &layout, &pal, &st, 0.0, hovered, none, tr_panel_monotonic_ms());
    gfx.surface_flush(surf);

    int status = gfx.surface_write_to_png(surf, cfg->render_preview_path);
    gfx.destroy(cr);
    gfx.surface_destroy(surf);
    tr_panel_close_editor(&st);
    tr_device_customs_free(st.devices);
    tr_panel_gfx_unload(&gfx);

    if (status != TR_CAIRO_STATUS_SUCCESS) {
        fprintf(stderr, "Failed to write preview PNG to %s (cairo status=%d)\n",
                cfg->render_preview_path, status);
        return 1;
    }
    printf("Rendered %dx%d (%dx HiDPI) preview -> %s (theme: %s)\n",
           w * scale, h * scale, scale, cfg->render_preview_path,
           pal.omarchy_detected ? pal.theme_name : "TailRemote Dark");
    return 0;
}

static uint64_t fuzz_next(uint64_t *s) {
    uint64_t x = *s ? *s : 0x9e3779b97f4a7c15ULL;
    x ^= x >> 12; x ^= x << 25; x ^= x >> 27;
    return (*s = x) * 0x2545F4914F6CDD1DULL;
}

static void fuzz_click_rect(tr_wl_panel_t *p, tr_rect_t r) {
    if (r.w <= 0.0 || r.h <= 0.0) return;
    double pad = (double)p->state.shadow_pad;
    tr_panel_inject_pointer_motion(p, r.x + r.w * 0.5 + pad, r.y + r.h * 0.5 + pad);
    tr_panel_inject_pointer_button(p, true);
    tr_panel_inject_pointer_button(p, false);
}

/* Right-click a row or press its three dots, then use the menu and the editor. */
static void fuzz_device_menu(tr_wl_panel_t *p, uint64_t *rng) {
    if (p->state.peer_count == 0) return;
    uint64_t r = fuzz_next(rng);
    size_t idx = (size_t)(fuzz_next(rng) % p->state.peer_count);
    tr_rect_t row = tr_panel_peer_row_rect(&p->layout, idx, p->scroll_y);
    bool has_action = p->state.peers[idx].online || p->state.peers[idx].can_wake;
    if (r & 1U) {
        fuzz_click_rect(p, tr_panel_peer_more_btn_rect(&row, has_action));
    } else {
        double pad = (double)p->state.shadow_pad;
        tr_panel_inject_pointer_motion(p, row.x + 20.0 + (double)(r >> 8 & 255U) + pad, row.y + 30.0 + pad);
        tr_panel_inject_right_click(p);
    }
    if (!p->state.menu_open || (r & 2U)) return; /* sometimes leave it open for other input */
    if (r & 4U) {
        tr_panel_inject_keyboard_key(p, (r & 8U) ? 108U : 103U);
        tr_panel_inject_keyboard_key(p, (r & 16U) ? TR_KEY_ENTER : TR_KEY_ESC);
    } else if (p->layout.menu_item_count > 0) {
        fuzz_click_rect(p, p->layout.menu_items[(r >> 16) % p->layout.menu_item_count]);
    }
}

static void fuzz_device_editor(tr_wl_panel_t *p, uint64_t *rng) {
    if (p->state.peer_count == 0) return;
    if (!p->state.editor_open) {
        size_t idx = (size_t)(fuzz_next(rng) % p->state.peer_count);
        tr_rect_t row = tr_panel_peer_row_rect(&p->layout, idx, p->scroll_y);
        bool has_action = p->state.peers[idx].online || p->state.peers[idx].can_wake;
        fuzz_click_rect(p, tr_panel_peer_more_btn_rect(&row, has_action));
        if (p->state.menu_open) fuzz_click_rect(p, p->layout.menu_items[p->layout.menu_item_count - 1]);
    }
    for (int i = 0; i < 90 && p->state.editor_open; ++i) {
        uint64_t r = fuzz_next(rng);
        static const uint32_t k_edit[] = { TR_KEY_BACKSPACE, 102, 105, 106, 107, 111 };
        if ((r & 7U) == 0) tr_panel_inject_keyboard_key(p, k_edit[(r >> 8) % 6U]);
        else               tr_panel_inject_keyboard_key(p, 2U + (uint32_t)((r >> 8) % 12U) + ((r & 8U) ? 14U : 0U));
    }
    if (!p->state.editor_open) return;
    uint64_t r = fuzz_next(rng);
    fuzz_click_rect(p, p->layout.editor_tiles[(r >> 8) % p->layout.editor_tile_count]);
    switch (r % 6U) {
    case 0: fuzz_click_rect(p, p->layout.editor_save); break;
    case 1: fuzz_click_rect(p, p->layout.editor_cancel); break;
    case 2: fuzz_click_rect(p, p->layout.editor_reset); break;
    case 3: tr_panel_inject_keyboard_key(p, TR_KEY_ENTER); break;
    case 4: tr_panel_inject_keyboard_key(p, TR_KEY_ESC); break;
    default: break; /* stays open for the next steps */
    }
}

void tr_panel_fuzz_step(tr_wl_panel_t *p, uint64_t *rng) {
    uint64_t r = fuzz_next(rng);
    switch (r % 13U) {
    case 0:
        tr_panel_inject_pointer_motion(
            p,
            (double)(fuzz_next(rng) % (uint64_t)(p->width > 0 ? p->width : 1)),
            (double)(fuzz_next(rng) % (uint64_t)(p->height > 0 ? p->height : 1)));
        break;
    case 1:
        tr_panel_inject_pointer_motion(
            p,
            p->layout.close_btn.x + p->layout.close_btn.w * 0.5,
            p->layout.close_btn.y + p->layout.close_btn.h * 0.5);
        tr_panel_inject_pointer_button(p, true);
        tr_panel_inject_pointer_motion(p, 0.0, 0.0);
        tr_panel_inject_pointer_button(p, false);
        break;
    case 2: fuzz_click_rect(p, (r & 16U) ? p->layout.tab_direct : p->layout.tab_tailscale); break;
    case 3:
        if (p->state.share_tab != TR_TAB_DIRECT) fuzz_click_rect(p, p->layout.tab_direct);
        fuzz_click_rect(p, p->layout.direct_toggle);
        break;
    case 4: {
        if (p->state.share_tab != TR_TAB_DIRECT) fuzz_click_rect(p, p->layout.tab_direct);
        if (!p->state.direct_enabled) fuzz_click_rect(p, p->layout.direct_toggle);
        if (p->state.direct_enabled) {
            tr_rect_t t[5] = { p->layout.direct_copy, p->layout.direct_qr,
                               p->layout.direct_rotate, p->layout.direct_addr,
                               p->layout.direct_port_pill };
            uint64_t pick = fuzz_next(rng) % 5U;
            fuzz_click_rect(p, t[pick]);
            if (pick == 4U && p->state.port_editing) {
                tr_panel_inject_keyboard_key(p, TR_KEY_BACKSPACE);
                tr_panel_inject_keyboard_key(p, TR_KEY_1 + (uint32_t)(fuzz_next(rng) % 8U));
                tr_panel_inject_keyboard_key(p, (r & 32U) ? TR_KEY_ENTER : TR_KEY_ESC);
            }
        }
        break;
    }
    case 5:
        if (p->state.share_tab != TR_TAB_TAILSCALE) fuzz_click_rect(p, p->layout.tab_tailscale);
        fuzz_click_rect(p, (r & 16U) ? p->layout.copy_btn : p->layout.qr_badge);
        break;
    case 6:
        tr_panel_inject_pointer_axis(
            p, ((r & 16U) ? 1.0 : -1.0) * (double)(12 + (fuzz_next(rng) % 48U)));
        break;
    case 7:
        if (p->state.peer_count > 0) {
            tr_rect_t row = tr_panel_peer_row_rect(&p->layout, (size_t)(fuzz_next(rng) % p->state.peer_count), p->scroll_y);
            if (row.y >= p->layout.peers_card.y && row.y + row.h <= p->layout.peers_card.y + p->layout.peers_card.h) {
                tr_rect_t btn = tr_panel_peer_action_btn_rect(&row);
                fuzz_click_rect(p, (r & 16U) ? tr_panel_peer_name_hit_rect(&row, &btn) : btn);
            }
        }
        break;
    case 8:
        fuzz_click_rect(p, (r & 16U) ? p->layout.footer_version : p->layout.launch_login_hit);
        break;
    case 10: fuzz_device_menu(p, rng); break;
    case 11: fuzz_device_editor(p, rng); break;
    case 12:
        p->state.ts_state = (tr_ts_state_t)(fuzz_next(rng) % ((uint64_t)TR_TS_STATE_ON + 1U));
        p->state.ts_turn_on_failed = (r & 32U) != 0;
        tr_panel_relayout(p);
        if (p->state.share_tab != TR_TAB_TAILSCALE) fuzz_click_rect(p, p->layout.tab_tailscale);
        if (r & 16U) fuzz_click_rect(p, p->layout.copy_btn);
        break;
    default: {
        uint64_t sub = fuzz_next(rng) % 3U;
        if (sub == 0) {
            tr_panel_inject_toplevel_configure(
                p,
                TR_PANEL_MIN_W + (int)(fuzz_next(rng) % (uint64_t)(TR_PANEL_MAX_W - TR_PANEL_MIN_W + 1)),
                TR_PANEL_MIN_H + (int)(fuzz_next(rng) % (uint64_t)(TR_PANEL_MAX_H - TR_PANEL_MIN_H + 1)));
        } else if (sub == 1) {
            p->kbd_mods = 0x04U;
            tr_panel_inject_keyboard_key(p, TR_KEY_C);
            p->kbd_mods = 0;
        } else {
            tr_panel_inject_keyboard_key(p, TR_KEY_F5);
        }
        break;
    }
    }
}
