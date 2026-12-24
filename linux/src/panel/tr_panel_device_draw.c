/* Device icon tiles, the device menu and the device editor. */
#include "tr_panel_icons.h"
#include "tr_panel_image.h"

#include <math.h>
#include <string.h>

#define FONT_UI "Inter, Sans"

static const tr_text_style_t k_menu_font = { FONT_UI, 13.0, TR_PANGO_WEIGHT_NORMAL, TR_PANGO_ALIGN_LEFT, TR_PANGO_ELLIPSIZE_END };
static const tr_text_style_t k_title_font = { FONT_UI, 14.0, TR_PANGO_WEIGHT_SEMIBOLD, TR_PANGO_ALIGN_LEFT, TR_PANGO_ELLIPSIZE_END };
static const tr_text_style_t k_field_font = { FONT_UI, 13.5, TR_PANGO_WEIGHT_NORMAL, TR_PANGO_ALIGN_LEFT, TR_PANGO_ELLIPSIZE_NONE };
static const tr_text_style_t k_btn_font = { FONT_UI, 13.0, TR_PANGO_WEIGHT_SEMIBOLD, TR_PANGO_ALIGN_CENTER, TR_PANGO_ELLIPSIZE_END };

static void fill_rect(const tr_gfx_t *g, cairo_t *cr, tr_rect_t r, double radius, tr_rgba_t col) {
    tr_panel_fill_stroke_rounded_rect(g, cr, r.x, r.y, r.w, r.h, radius, col, col, 0.0);
}

static void draw_scrim(const tr_gfx_t *g, cairo_t *cr, const tr_layout_t *l, double alpha) {
    g->set_source_rgba(cr, 0.0, 0.0, 0.0, alpha);
    g->rectangle(cr, 0.0, 0.0, (double)l->width, (double)l->height);
    g->fill(cr);
}

void tr_panel_draw_peer_tile(const tr_gfx_t *g, cairo_t *cr, const tr_panel_state_t *st,
                             const tr_panel_peer_t *peer, double x, double y, double size,
                             const tr_palette_t *pal) {
    const tr_device_custom_t *c = tr_device_customs_find(st->devices, peer->id, peer->dns);
    if (c && c->pixels) {
        tr_panel_draw_image(g, cr, c->pixels, x, y, size, TR_BTN_RADIUS, peer->online ? 1.0 : 0.45);
        return;
    }
    int icon = c ? tr_device_icon_index(c->icon) : -1;
    if (icon < 0) icon = peer->is_desktop ? TR_ICON_DESKTOP : TR_ICON_LAPTOP;
    fill_rect(g, cr, (tr_rect_t){ x, y, size, size }, TR_BTN_RADIUS, pal->btn_secondary);
    tr_rgba_t col = !peer->online ? pal->fg_muted : peer->incoming ? pal->accent_icon : pal->fg;
    tr_panel_draw_icon(g, cr, (tr_icon_t)icon, x + size * 0.5, y + size * 0.5, 18.0, col, pal);
}

static void draw_menu(const tr_gfx_t *g, cairo_t *cr, const tr_layout_t *l, const tr_palette_t *pal,
                      const tr_panel_state_t *st, tr_hit_t hovered) {
    /* The dimmed window separates the flat menu from controls of the same colour. */
    draw_scrim(g, cr, l, pal->is_light ? 0.16 : 0.40);
    fill_rect(g, cr, l->menu_card, TR_BTN_RADIUS, pal->is_light ? pal->surface : pal->btn_secondary);
    tr_menu_item_t items[TR_MENU_MAX_ITEMS];
    size_t n = tr_panel_menu_items(&st->menu_peer, items);
    for (size_t i = 0; i < n && i < l->menu_item_count; ++i) {
        tr_rect_t r = l->menu_items[i];
        if (hovered.kind == TR_HIT_MENU_ITEM && hovered.peer_index == (int)i) {
            fill_rect(g, cr, r, TR_SMALL_RADIUS, pal->btn_secondary_hover);
        }
        const char *label = "Edit device";
        tr_icon_t icon = TR_ICON_EDIT;
        if (items[i] == TR_MENU_ACTION) {
            label = tr_panel_peer_action_label(&st->menu_peer);
            icon = st->menu_peer.online ? TR_ICON_DESKTOP : TR_ICON_POWER;
        } else if (items[i] == TR_MENU_COPY_LINK) {
            label = "Copy link";
            icon = TR_ICON_LINK;
        }
        tr_panel_draw_icon(g, cr, icon, r.x + 18.0, r.y + r.h * 0.5, 16.0, pal->fg, pal);
        tr_panel_draw_text_box(g, cr, label, r.x + 36.0, r.y, r.w - 46.0, r.h, &k_menu_font, pal->fg);
    }
}

static void draw_name_field(const tr_gfx_t *g, cairo_t *cr, tr_rect_t r, const tr_palette_t *pal,
                            const tr_panel_state_t *st) {
    const tr_text_edit_t *e = &st->editor_name;
    const double inset = 10.0, w = r.w - 2.0 * inset;
    fill_rect(g, cr, r, TR_BTN_RADIUS, pal->bg);

    char before[TR_TEXT_EDIT_CAP];
    memcpy(before, e->text, e->caret);
    before[e->caret] = '\0';
    double caret = 0.0, text_w = 0.0, h = 0.0;
    if (e->caret > 0) tr_panel_measure_text(g, cr, before, &k_field_font, 0.0, &caret, &h);
    if (e->len > 0) tr_panel_measure_text(g, cr, e->text, &k_field_font, 0.0, &text_w, &h);
    /* Keep the caret visible when the name is longer than the field. */
    double shift = caret > w - 2.0 ? caret - (w - 2.0) : 0.0;
    double x = r.x + inset - shift, line_h = 20.0, line_y = r.y + (r.h - line_h) * 0.5;

    g->save(cr);
    g->rectangle(cr, r.x + inset - 1.0, r.y, w + 2.0, r.h);
    g->clip(cr);
    if (e->len == 0) {
        tr_text_style_t hint = k_field_font;
        hint.ellipsize = TR_PANGO_ELLIPSIZE_END;
        tr_panel_draw_text_box(g, cr, st->editor_peer.hostname, x, r.y, w, r.h, &hint, pal->fg_muted);
    } else {
        if (e->select_all) {
            fill_rect(g, cr, (tr_rect_t){ x - 1.0, line_y, text_w + 2.0, line_h }, 3.0, pal->btn_secondary_hover);
        }
        tr_panel_draw_text_box(g, cr, e->text, x, r.y, text_w + 40.0, r.h, &k_field_font, pal->fg);
    }
    if (!e->select_all) {
        fill_rect(g, cr, (tr_rect_t){ floor(x + caret), line_y + 1.0, 1.5, line_h - 2.0 }, 0.0, pal->fg);
    }
    g->restore(cr);
}

static void draw_editor(const tr_gfx_t *g, cairo_t *cr, const tr_layout_t *l, const tr_palette_t *pal,
                        const tr_panel_state_t *st, tr_hit_t hovered, tr_hit_t pressed) {
    draw_scrim(g, cr, l, pal->is_light ? 0.28 : 0.56);
    tr_rect_t card = l->editor_card;
    fill_rect(g, cr, card, TR_CARD_RADIUS, pal->surface);
    tr_panel_draw_text_box(g, cr, "Edit device", l->editor_field.x, card.y + 12.0, l->editor_field.w, 22.0,
                           &k_title_font, pal->fg);
    draw_name_field(g, cr, l->editor_field, pal, st);

    for (size_t i = 0; i < l->editor_tile_count; ++i) {
        tr_rect_t r = l->editor_tiles[i];
        bool on = st->editor_icon == (int)i;
        bool hot = hovered.kind == TR_HIT_EDITOR_ICON && hovered.peer_index == (int)i;
        fill_rect(g, cr, r, TR_BTN_RADIUS, on || hot ? pal->btn_secondary_hover : pal->btn_secondary);
        if (i == TR_DEVICE_ICON_COUNT && st->editor_image) {
            double inset = on ? 5.0 : 7.0;
            tr_panel_draw_image(g, cr, st->editor_image, r.x + inset, r.y + inset, r.w - 2.0 * inset,
                                TR_SMALL_RADIUS, 1.0);
        } else {
            tr_panel_draw_icon(g, cr, (tr_icon_t)i, r.x + r.w * 0.5, r.y + r.h * 0.5, 20.0,
                               on ? pal->accent_icon : pal->fg, pal);
        }
    }

    if (st->editor_can_reset) {
        tr_palette_t danger = *pal;
        danger.btn_secondary_fg = pal->destructive;
        tr_panel_draw_secondary_btn(g, cr, l->editor_reset, "Reset", false,
                                    hovered.kind == TR_HIT_EDITOR_RESET, pressed.kind == TR_HIT_EDITOR_RESET,
                                    &k_btn_font, &danger);
    }
    tr_panel_draw_secondary_btn(g, cr, l->editor_cancel, "Cancel", false,
                                hovered.kind == TR_HIT_EDITOR_CANCEL, pressed.kind == TR_HIT_EDITOR_CANCEL,
                                &k_btn_font, pal);
    tr_palette_t strong = *pal;
    strong.btn_secondary = pal->btn_secondary_hover;
    tr_panel_draw_secondary_btn(g, cr, l->editor_save, "Save", false,
                                hovered.kind == TR_HIT_EDITOR_SAVE, pressed.kind == TR_HIT_EDITOR_SAVE,
                                &k_btn_font, &strong);
}

void tr_panel_draw_device_overlays(const tr_gfx_t *g, cairo_t *cr, const tr_layout_t *l,
                                   const tr_palette_t *pal, const tr_panel_state_t *st,
                                   tr_hit_t hovered, tr_hit_t pressed) {
    if (st->menu_open) draw_menu(g, cr, l, pal, st, hovered);
    if (st->editor_open) draw_editor(g, cr, l, pal, st, hovered, pressed);
}
