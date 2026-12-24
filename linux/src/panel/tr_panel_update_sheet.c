#include "tr_panel_view.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

void tr_panel_draw_window_shadow(const tr_gfx_t *g, cairo_t *cr,
                                 double x, double y, double w, double h,
                                 double radius, const tr_palette_t *pal) {
    const int steps = 18;
    const double peak = pal->is_light ? 0.022 : 0.044;
    for (int i = steps; i >= 1; --i) {
        double t = (double)i / (double)steps;
        double spread = t * 27.0;
        double dy = 1.0 + t * 5.0;
        double a = peak * exp(-3.2 * t * t);
        tr_panel_path_rounded_rect(g, cr,
                                   x - spread, y - spread * 0.65 + dy,
                                   w + spread * 2.0, h + spread * 1.65,
                                   radius + spread * 0.55);
        g->set_source_rgba(cr, 0.0, 0.0, 0.0, a);
        g->fill(cr);
    }
    tr_panel_path_rounded_rect(g, cr, x - 0.5, y + 0.8, w + 1.0, h + 1.0, radius + 0.5);
    g->set_source_rgba(cr, 0.0, 0.0, 0.0, pal->is_light ? 0.055 : 0.12);
    g->fill(cr);
}

void tr_panel_draw_icon_update_arrow(const tr_gfx_t *g, cairo_t *cr,
                                     double cx, double cy, double r,
                                     tr_rgba_t circle_col, tr_rgba_t arrow_col) {
    tr_panel_draw_circle_dot(g, cr, cx, cy, r, circle_col);
    g->save(cr);
    tr_panel_set_color(g, cr, arrow_col);
    g->set_line_width(cr, r > 10.0 ? 2.0 : 1.6);
    g->set_line_cap(cr, TR_CAIRO_LINE_CAP_ROUND);
    g->set_line_join(cr, TR_CAIRO_LINE_JOIN_ROUND);
    double stem = r * 0.44;
    double wing = r * 0.34;
    g->move_to(cr, cx, cy + stem);
    g->line_to(cr, cx, cy - stem);
    g->move_to(cr, cx - wing, cy - stem + wing);
    g->line_to(cr, cx, cy - stem);
    g->line_to(cr, cx + wing, cy - stem + wing);
    g->stroke(cr);
    g->restore(cr);
}

static void draw_wrapped_text(const tr_gfx_t *g, cairo_t *cr, const char *text,
                              double x, double y, double w, double h,
                              const tr_text_style_t *st, tr_rgba_t color) {
    if (!text || !text[0] || w <= 4.0 || h <= 4.0) return;

    g->save(cr);
    g->rectangle(cr, x, y, w, h);
    g->clip(cr);

    if (g->has_pango) {
        PangoLayout *layout = g->pango_cairo_create_layout(cr);
        PangoFontDescription *desc = g->pango_font_description_new();
        g->pango_font_description_set_family(desc, st->family);
        g->pango_font_description_set_weight(desc, st->weight);
        g->pango_font_description_set_absolute_size(desc, st->size_px * (double)TR_PANGO_SCALE);
        g->pango_layout_set_font_description(layout, desc);
        g->pango_layout_set_single_paragraph_mode(layout, 0);
        g->pango_layout_set_width(layout, (int)(w * (double)TR_PANGO_SCALE));
        if (g->pango_layout_set_wrap) {
            g->pango_layout_set_wrap(layout, TR_PANGO_WRAP_WORD_CHAR);
        }
        g->pango_layout_set_alignment(layout, st->align);
        g->pango_layout_set_ellipsize(layout, TR_PANGO_ELLIPSIZE_NONE);
        g->pango_layout_set_text(layout, text, -1);

        tr_panel_set_color(g, cr, color);
        g->move_to(cr, floor(x + 0.5), floor(y + 0.5));
        g->pango_cairo_show_layout(cr, layout);

        g->pango_font_description_free(desc);
        g->g_object_unref(layout);
    } else {
        tr_panel_draw_text_box(g, cr, text, x, y, w, st->size_px * 1.4, st, color);
    }

    g->restore(cr);
}

void tr_panel_draw_update_sheet(const tr_gfx_t *g, cairo_t *cr,
                                const tr_layout_t *l, const tr_palette_t *pal,
                                const tr_panel_state_t *st,
                                tr_hit_t hovered, tr_hit_t pressed) {
    if (!st || !st->update_sheet_open) return;

    g->set_source_rgba(cr, 0.0, 0.0, 0.0, pal->is_light ? 0.28 : 0.56);
    g->rectangle(cr, 0.0, 0.0, (double)l->width, (double)l->height);
    g->fill(cr);

    tr_rect_t card = l->update_sheet_card;
    tr_panel_draw_card(g, cr, card, pal);

    const tr_text_style_t f_title = { "Inter, Sans", 15.0, TR_PANGO_WEIGHT_SEMIBOLD, TR_PANGO_ALIGN_LEFT, TR_PANGO_ELLIPSIZE_END };
    const tr_text_style_t f_notes = { "Inter, Sans", 12.5, TR_PANGO_WEIGHT_NORMAL, TR_PANGO_ALIGN_LEFT, TR_PANGO_ELLIPSIZE_NONE };
    const tr_text_style_t f_btn   = { "Inter, Sans", 12.5, TR_PANGO_WEIGHT_SEMIBOLD, TR_PANGO_ALIGN_CENTER, TR_PANGO_ELLIPSIZE_END };

    double pad = (double)TR_CARD_PAD;
    double ix = card.x + pad + 10.0;
    double iy = card.y + pad + 11.0;
    tr_panel_draw_icon_update_arrow(g, cr, ix, iy, 10.0, pal->accent, pal->accent_fg);

    double tx = card.x + pad + 28.0;
    double tw = card.x + card.w - pad - tx;
    char title[96];
    snprintf(title, sizeof(title), "TailRemote v%s",
             st->update_latest[0] ? st->update_latest : TAILREMOTE_VERSION);
    tr_panel_draw_text_box(g, cr, title, tx, card.y + pad, tw, 22.0, &f_title, pal->fg);

    const char *notes = st->update_notes[0]
                            ? st->update_notes
                            : "A new version of TailRemote is ready to install.";
    double notes_y = card.y + pad + 22.0 + 12.0;
    double notes_h = l->update_sheet_now_btn.y - notes_y - 12.0;
    draw_wrapped_text(g, cr, notes, card.x + pad, notes_y, card.w - 2.0 * pad, notes_h,
                      &f_notes, pal->fg_secondary);

    bool later_hot = (hovered.kind == TR_HIT_UPDATE_SHEET_LATER);
    bool later_prs = (pressed.kind == TR_HIT_UPDATE_SHEET_LATER);
    tr_panel_draw_secondary_btn(g, cr, l->update_sheet_later_btn, "Later",
                                false, later_hot, later_prs, &f_btn, pal);

    bool now_hot = (hovered.kind == TR_HIT_UPDATE_SHEET_NOW);
    bool now_prs = (pressed.kind == TR_HIT_UPDATE_SHEET_NOW);
    tr_palette_t strong = *pal;
    strong.btn_secondary = pal->btn_secondary_hover;
    tr_panel_draw_secondary_btn(g, cr, l->update_sheet_now_btn, "Update now",
                                false, now_hot, now_prs, &f_btn, &strong);
}
