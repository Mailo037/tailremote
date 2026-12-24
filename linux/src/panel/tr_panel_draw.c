#include "tr_panel_icons.h"

#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

void tr_panel_set_color(const tr_gfx_t *g, cairo_t *cr, tr_rgba_t c) {
    g->set_source_rgba(cr, c.r, c.g, c.b, c.a);
}

void tr_panel_path_rounded_rect(const tr_gfx_t *g, cairo_t *cr,
                                double x, double y, double w, double h, double r) {
    if (r > w * 0.5) r = w * 0.5;
    if (r > h * 0.5) r = h * 0.5;
    if (r < 0.0) r = 0.0;
    g->new_sub_path(cr);
    g->arc(cr, x + w - r, y + r, r, -M_PI * 0.5, 0.0);
    g->arc(cr, x + w - r, y + h - r, r, 0.0, M_PI * 0.5);
    g->arc(cr, x + r, y + h - r, r, M_PI * 0.5, M_PI);
    g->arc(cr, x + r, y + r, r, M_PI, M_PI * 1.5);
    g->close_path(cr);
}

void tr_panel_fill_stroke_rounded_rect(const tr_gfx_t *g, cairo_t *cr,
                                       double x, double y, double w, double h, double r,
                                       tr_rgba_t fill, tr_rgba_t stroke, double stroke_w) {
    tr_panel_path_rounded_rect(g, cr, x, y, w, h, r);
    if (fill.a > 0.001) {
        tr_panel_set_color(g, cr, fill);
        if (stroke_w > 0.0 && stroke.a > 0.001) {
            g->fill_preserve(cr);
        } else {
            g->fill(cr);
            return;
        }
    }
    if (stroke_w > 0.0 && stroke.a > 0.001) {
        g->new_path(cr);
        double half = stroke_w * 0.5;
        tr_panel_path_rounded_rect(g, cr, x + half, y + half, w - stroke_w, h - stroke_w,
                                   (r > half) ? (r - half) : 0.0);
        tr_panel_set_color(g, cr, stroke);
        g->set_line_width(cr, stroke_w);
        g->stroke(cr);
    }
}

void tr_panel_draw_card(const tr_gfx_t *g, cairo_t *cr, tr_rect_t r, const tr_palette_t *pal) {
    tr_panel_fill_stroke_rounded_rect(g, cr, r.x, r.y, r.w, r.h, (double)TR_CARD_RADIUS,
                                      pal->surface, pal->surface, 0.0);
}

void tr_panel_draw_circle_dot(const tr_gfx_t *g, cairo_t *cr,
                              double cx, double cy, double r, tr_rgba_t col) {
    g->new_sub_path(cr);
    g->arc(cr, cx, cy, r, 0.0, 2.0 * M_PI);
    tr_panel_set_color(g, cr, col);
    g->fill(cr);
}

void tr_panel_measure_text(const tr_gfx_t *g, cairo_t *cr, const char *text,
                           const tr_text_style_t *st, double max_w,
                           double *out_w, double *out_h) {
    if (!text || !text[0]) {
        if (out_w) *out_w = 0;
        if (out_h) *out_h = st->size_px;
        return;
    }
    if (g->has_pango) {
        PangoLayout *layout = g->pango_cairo_create_layout(cr);
        PangoFontDescription *desc = g->pango_font_description_new();
        g->pango_font_description_set_family(desc, st->family);
        g->pango_font_description_set_weight(desc, st->weight);
        g->pango_font_description_set_absolute_size(desc, st->size_px * (double)TR_PANGO_SCALE);
        g->pango_layout_set_font_description(layout, desc);
        g->pango_layout_set_single_paragraph_mode(layout, 1);
        if (max_w > 0.0) {
            g->pango_layout_set_width(layout, (int)(max_w * (double)TR_PANGO_SCALE));
            g->pango_layout_set_ellipsize(layout, st->ellipsize);
        }
        g->pango_layout_set_text(layout, text, -1);
        int pw = 0, ph = 0;
        g->pango_layout_get_pixel_size(layout, &pw, &ph);
        if (out_w) *out_w = (double)pw;
        if (out_h) *out_h = (double)ph;
        g->pango_font_description_free(desc);
        g->g_object_unref(layout);
    } else {
        g->select_font_face(cr, st->family, TR_CAIRO_FONT_SLANT_NORMAL,
                            st->weight >= TR_PANGO_WEIGHT_SEMIBOLD
                                ? TR_CAIRO_FONT_WEIGHT_BOLD
                                : TR_CAIRO_FONT_WEIGHT_NORMAL);
        g->set_font_size(cr, st->size_px);
        cairo_text_extents_t ext;
        g->text_extents(cr, text, &ext);
        if (out_w) *out_w = (max_w > 0.0 && ext.x_advance > max_w) ? max_w : ext.x_advance;
        if (out_h) *out_h = st->size_px * 1.25;
    }
}

void tr_panel_draw_text_box(const tr_gfx_t *g, cairo_t *cr, const char *text,
                            double x, double y, double w, double h,
                            const tr_text_style_t *st, tr_rgba_t color) {
    if (!text || !text[0] || w <= 1.0) return;

    if (g->has_pango) {
        PangoLayout *layout = g->pango_cairo_create_layout(cr);
        PangoFontDescription *desc = g->pango_font_description_new();
        g->pango_font_description_set_family(desc, st->family);
        g->pango_font_description_set_weight(desc, st->weight);
        g->pango_font_description_set_absolute_size(desc, st->size_px * (double)TR_PANGO_SCALE);
        g->pango_layout_set_font_description(layout, desc);
        g->pango_layout_set_single_paragraph_mode(layout, 1);
        /* Without ellipsis a width would wrap the text; callers clip instead. */
        g->pango_layout_set_width(layout, st->ellipsize == TR_PANGO_ELLIPSIZE_NONE
                                              ? -1 : (int)(w * (double)TR_PANGO_SCALE));
        g->pango_layout_set_alignment(layout, st->align);
        g->pango_layout_set_ellipsize(layout, st->ellipsize);
        g->pango_layout_set_text(layout, text, -1);

        int pw = 0, ph = 0;
        g->pango_layout_get_pixel_size(layout, &pw, &ph);
        double ty = floor(y + (h - (double)ph) * 0.5 + 0.5);

        g->save(cr);
        tr_panel_set_color(g, cr, color);
        g->move_to(cr, floor(x + 0.5), ty);
        g->pango_cairo_show_layout(cr, layout);
        g->restore(cr);

        g->pango_font_description_free(desc);
        g->g_object_unref(layout);
    } else {
        g->save(cr);
        g->rectangle(cr, x, y, w, h);
        g->clip(cr);
        g->select_font_face(cr, st->family, TR_CAIRO_FONT_SLANT_NORMAL,
                            st->weight >= TR_PANGO_WEIGHT_SEMIBOLD
                                ? TR_CAIRO_FONT_WEIGHT_BOLD
                                : TR_CAIRO_FONT_WEIGHT_NORMAL);
        g->set_font_size(cr, st->size_px);
        cairo_text_extents_t ext;
        g->text_extents(cr, text, &ext);
        double tx = x;
        if (st->align == TR_PANGO_ALIGN_CENTER) {
            tx = x + (w - ext.x_advance) * 0.5;
        } else if (st->align == TR_PANGO_ALIGN_RIGHT) {
            tx = x + w - ext.x_advance;
        }
        double ty = floor(y + (h + st->size_px * 0.72) * 0.5 + 0.5);
        tr_panel_set_color(g, cr, color);
        g->move_to(cr, floor(tx + 0.5), ty);
        g->show_text(cr, text);
        g->restore(cr);
    }
}

/* ============================================================================
 * Signature TailRemote Vector Icons & QR Code Renderer
 * ============================================================================ */

void tr_panel_draw_icon_close(const tr_gfx_t *g, cairo_t *cr,
                              double cx, double cy, tr_rgba_t col) {
    g->save(cr);
    tr_panel_set_color(g, cr, col);
    g->set_line_width(cr, 1.5);
    g->set_line_cap(cr, TR_CAIRO_LINE_CAP_ROUND);
    double d = 4.5;
    g->move_to(cr, cx - d, cy - d);
    g->line_to(cr, cx + d, cy + d);
    g->move_to(cr, cx + d, cy - d);
    g->line_to(cr, cx - d, cy + d);
    g->stroke(cr);
    g->restore(cr);
}

/* One node above two others, sized for the 40px share card tile */
void tr_panel_draw_icon_network(const tr_gfx_t *g, cairo_t *cr,
                                double cx, double cy, tr_rgba_t col, const tr_palette_t *pal) {
    static const double k_nodes[3][2] = { { 0.0, -4.9 }, { -5.4, 5.0 }, { 5.4, 5.0 } };
    g->save(cr);
    g->translate(cr, cx, cy);
    g->scale(cr, 40.0 / 36.0, 40.0 / 36.0);
    g->set_line_width(cr, 1.65);
    g->set_line_cap(cr, TR_CAIRO_LINE_CAP_ROUND);
    g->set_line_join(cr, TR_CAIRO_LINE_JOIN_ROUND);
    tr_panel_set_color(g, cr, col);
    g->move_to(cr, 0.0, -2.6);
    g->line_to(cr, 0.0, 0.3);
    g->move_to(cr, -5.4, 2.8);
    g->line_to(cr, -5.4, 0.3);
    g->line_to(cr, 5.4, 0.3);
    g->line_to(cr, 5.4, 2.8);
    g->stroke(cr);
    for (int i = 0; i < 3; ++i) {
        tr_panel_path_rounded_rect(g, cr, k_nodes[i][0] - 2.5, k_nodes[i][1] - 2.2, 5.0, 4.4, 1.4);
        tr_panel_set_color(g, cr, tr_panel_rgba_with_alpha(col, pal->is_light ? 0.20 : 0.26));
        g->fill_preserve(cr);
        tr_panel_set_color(g, cr, col);
        g->stroke(cr);
    }
    g->restore(cr);
}

void tr_panel_draw_icon_more(const tr_gfx_t *g, cairo_t *cr,
                             double cx, double cy, tr_rgba_t col) {
    for (int i = -1; i <= 1; ++i) {
        tr_panel_draw_circle_dot(g, cr, cx, cy + (double)i * 5.0, 1.6, col);
    }
}

void tr_panel_draw_logo(const tr_gfx_t *g, cairo_t *cr, tr_rect_t r, const tr_palette_t *pal) {
    double cx = r.x + r.w * 0.5, cy = r.y + r.h * 0.5;
    tr_panel_fill_stroke_rounded_rect(g, cr, r.x, r.y, r.w, r.h, (double)TR_SMALL_RADIUS,
                                      pal->btn_secondary_hover, pal->fg, 0.0);
    g->save(cr);
    tr_panel_set_color(g, cr, pal->fg);
    g->set_line_width(cr, 1.55);
    g->set_line_cap(cr, TR_CAIRO_LINE_CAP_ROUND);
    g->set_line_join(cr, TR_CAIRO_LINE_JOIN_ROUND);
    tr_panel_path_rounded_rect(g, cr, cx - 6.2, cy - 5.0, 12.4, 8.2, 1.6);
    g->stroke(cr);
    g->move_to(cr, cx, cy + 3.4);
    g->line_to(cr, cx, cy + 5.7);
    g->move_to(cr, cx - 3.4, cy + 5.7);
    g->line_to(cr, cx + 3.4, cy + 5.7);
    g->stroke(cr);
    g->restore(cr);
}

void tr_panel_draw_icon_chevron_down(const tr_gfx_t *g, cairo_t *cr,
                                     double cx, double cy, tr_rgba_t col) {
    g->save(cr);
    tr_panel_set_color(g, cr, col);
    g->set_line_width(cr, 1.4);
    g->set_line_cap(cr, TR_CAIRO_LINE_CAP_ROUND);
    g->set_line_join(cr, TR_CAIRO_LINE_JOIN_ROUND);
    g->move_to(cr, cx - 3.4, cy - 1.5);
    g->line_to(cr, cx, cy + 1.9);
    g->line_to(cr, cx + 3.4, cy - 1.5);
    g->stroke(cr);
    g->restore(cr);
}

void tr_panel_draw_icon_question_circle(const tr_gfx_t *g, cairo_t *cr,
                                        double cx, double cy, tr_rgba_t col) {
    g->save(cr);
    tr_panel_set_color(g, cr, tr_panel_rgba_with_alpha(col, 0.85));
    g->set_line_width(cr, 1.05);
    g->new_sub_path(cr);
    g->arc(cr, cx, cy, 5.2, 0.0, 2.0 * M_PI);
    g->stroke(cr);

    tr_panel_set_color(g, cr, col);
    g->set_line_cap(cr, TR_CAIRO_LINE_CAP_ROUND);
    g->new_sub_path(cr);
    g->arc(cr, cx, cy - 1.4, 1.6, M_PI, M_PI * 0.2);
    g->line_to(cr, cx, cy + 0.6);
    g->stroke(cr);

    g->new_sub_path(cr);
    g->arc(cr, cx, cy + 2.5, 0.7, 0.0, 2.0 * M_PI);
    g->fill(cr);
    g->restore(cr);
}

void tr_panel_draw_checkbox(const tr_gfx_t *g, cairo_t *cr, tr_rect_t r,
                            bool checked, bool hovered, const tr_palette_t *pal) {
    /* Neutral box; only the check mark carries the accent. */
    tr_rgba_t bg = checked || hovered ? pal->btn_secondary_hover : pal->btn_secondary;
    tr_panel_fill_stroke_rounded_rect(g, cr, r.x, r.y, r.w, r.h, 4.5, bg, bg, 0.0);
    if (!checked) return;
    g->save(cr);
    tr_panel_set_color(g, cr, hovered ? pal->accent_hover : pal->accent_icon);
    g->set_line_width(cr, 1.7);
    g->set_line_cap(cr, TR_CAIRO_LINE_CAP_ROUND);
    g->set_line_join(cr, TR_CAIRO_LINE_JOIN_ROUND);
    g->move_to(cr, r.x + r.w * 0.24, r.y + r.h * 0.52);
    g->line_to(cr, r.x + r.w * 0.43, r.y + r.h * 0.72);
    g->line_to(cr, r.x + r.w * 0.77, r.y + r.h * 0.30);
    g->stroke(cr);
    g->restore(cr);
}

static void draw_icon_check(const tr_gfx_t *g, cairo_t *cr,
                            double cx, double cy, tr_rgba_t col) {
    g->save(cr);
    tr_panel_set_color(g, cr, col);
    g->set_line_width(cr, 1.8);
    g->set_line_cap(cr, TR_CAIRO_LINE_CAP_ROUND);
    g->set_line_join(cr, TR_CAIRO_LINE_JOIN_ROUND);
    g->move_to(cr, cx - 4.2, cy + 0.2);
    g->line_to(cr, cx - 1.2, cy + 3.2);
    g->line_to(cr, cx + 4.4, cy - 3.0);
    g->stroke(cr);
    g->restore(cr);
}

void tr_panel_draw_icon_refresh(const tr_gfx_t *g, cairo_t *cr,
                                double cx, double cy, tr_rgba_t col) {
    g->save(cr);
    tr_panel_set_color(g, cr, col);
    g->set_line_width(cr, 1.5);
    g->set_line_cap(cr, TR_CAIRO_LINE_CAP_ROUND);
    g->set_line_join(cr, TR_CAIRO_LINE_JOIN_ROUND);
    /* Almost a full turn with the gap and the arrow head on the right */
    const double r = 5.2, gap = 40.0 * M_PI / 180.0, head = 2.7;
    g->arc(cr, cx, cy, r, gap, 2.0 * M_PI - gap);
    g->stroke(cr);
    double ex = cx + r * cos(-gap), ey = cy + r * sin(-gap);
    double w1 = -175.0 * M_PI / 180.0, w2 = -85.0 * M_PI / 180.0;
    g->move_to(cr, ex + cos(w1) * head, ey + sin(w1) * head);
    g->line_to(cr, ex, ey);
    g->line_to(cr, ex + cos(w2) * head, ey + sin(w2) * head);
    g->stroke(cr);
    g->restore(cr);
}

void tr_panel_draw_signal_bars(const tr_gfx_t *g, cairo_t *cr,
                               double x, double bottom_y,
                               int active_bars, tr_rgba_t active_col, tr_rgba_t inactive_col) {
    const double bw = 2.5;
    const double gap = 1.5;
    for (int i = 0; i < 3; ++i) {
        double bh = 4.0 + (double)i * 2.8;
        double bx = x + (double)i * (bw + gap);
        tr_panel_path_rounded_rect(g, cr, bx, bottom_y - bh, bw, bh, 1.0);
        tr_panel_set_color(g, cr, (i < active_bars) ? active_col : inactive_col);
        g->fill(cr);
    }
}

void tr_panel_draw_toggle_switch(const tr_gfx_t *g, cairo_t *cr,
                                 tr_rect_t r, bool on, bool hovered, const tr_palette_t *pal) {
    tr_rgba_t track = on ? (hovered ? pal->good : pal->fg)
                         : (hovered ? pal->btn_secondary_hover : pal->toggle_off);
    tr_panel_fill_stroke_rounded_rect(g, cr, r.x, r.y, r.w, r.h, (double)TR_BTN_RADIUS, track, track, 0.0);
    const double pad = 2.5, knob = r.h - pad * 2.0;
    double kx = on ? (r.x + r.w - pad - knob) : (r.x + pad);
    tr_rgba_t knob_col = on ? pal->surface : pal->fg_muted;
    tr_panel_fill_stroke_rounded_rect(g, cr, kx, r.y + pad, knob, knob, (double)TR_SMALL_RADIUS,
                                      knob_col, knob_col, 0.0);
}

/* One-corner rounded rect path for TailRemote's architectural QR finder patterns */
static void path_one_corner_rect(const tr_gfx_t *g, cairo_t *cr,
                                 double x, double y, double w, double h,
                                 int corner, double radius) {
    double tl = (corner == 0) ? radius : 0.0;
    double tr = (corner == 1) ? radius : 0.0;
    double bl = (corner == 2) ? radius : 0.0;
    g->new_sub_path(cr);
    if (tr > 0.0) {
        g->arc(cr, x + w - tr, y + tr, tr, -M_PI * 0.5, 0.0);
    } else {
        g->move_to(cr, x + w, y);
    }
    g->line_to(cr, x + w, y + h);
    if (bl > 0.0) {
        g->arc(cr, x + bl, y + h - bl, bl, M_PI * 0.5, M_PI);
    } else {
        g->line_to(cr, x, y + h);
    }
    if (tl > 0.0) {
        g->arc(cr, x + tl, y + tl, tl, M_PI, M_PI * 1.5);
    } else {
        g->line_to(cr, x, y);
    }
    g->close_path(cr);
}

void tr_panel_draw_qr_badge(const tr_gfx_t *g, cairo_t *cr, tr_rect_t badge,
                            const uint8_t qr_buf[MINIQR_BUF_LEN], bool qr_valid,
                            bool hovered, const tr_palette_t *pal) {
    if (!pal->is_light) {
        tr_rgba_t plate = hovered ? tr_panel_rgba_make(1.0, 1.0, 1.0, 1.0)
                                  : tr_panel_rgba_make(241.0 / 255.0, 241.0 / 255.0, 242.0 / 255.0, 1.0);
        tr_panel_fill_stroke_rounded_rect(g, cr, badge.x, badge.y, badge.w, badge.h,
                                          (double)TR_BTN_RADIUS, plate, plate, 0.0);
    }

    if (!qr_valid) return;
    int n = miniqr_getSize(qr_buf);
    if (n < 21) return;

    double inset = pal->is_light ? 0.0 : 4.0;
    double avail = badge.w - inset * 2.0;
    double m = avail / (double)n;
    double qx = badge.x + inset;
    double qy = badge.y + inset;

    tr_rgba_t ink = tr_panel_rgba_make(0x14 / 255.0, 0x16 / 255.0, 0x1A / 255.0, 1.0);
    g->save(cr);
    /* Clip all four corners at the finder radius */
    tr_panel_path_rounded_rect(g, cr, qx, qy, avail, avail, 2.5 * m);
    g->clip(cr);
    tr_panel_set_color(g, cr, ink);

    /* Non-finder data modules with 0.16px overlap */
    double ov = 0.16;
    for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
            bool is_finder = (x < 7 && y < 7) || (x >= n - 7 && y < 7) || (x < 7 && y >= n - 7);
            if (is_finder) continue;
            if (miniqr_getModule(qr_buf, x, y)) {
                g->rectangle(cr, qx + (double)x * m - ov * 0.5,
                             qy + (double)y * m - ov * 0.5,
                             m + ov, m + ov);
            }
        }
    }
    g->fill(cr);

    /* Three 7x7 finder patterns with only the outer-facing corner rounded */
    const int finders[3][3] = {
        { 0, 0, 0 },       /* top-left */
        { n - 7, 0, 1 },   /* top-right */
        { 0, n - 7, 2 },   /* bottom-left */
    };
    g->set_line_join(cr, TR_CAIRO_LINE_JOIN_MITER);
    for (int i = 0; i < 3; ++i) {
        double bx = qx + (double)finders[i][0] * m;
        double by = qy + (double)finders[i][1] * m;
        int corner = finders[i][2];

        g->set_line_width(cr, m);
        path_one_corner_rect(g, cr, bx + 0.5 * m, by + 0.5 * m, 6.0 * m, 6.0 * m, corner, 2.0 * m);
        g->stroke(cr);

        path_one_corner_rect(g, cr, bx + 2.0 * m, by + 2.0 * m, 3.0 * m, 3.0 * m, corner, 1.0 * m);
        g->fill(cr);
    }
    g->restore(cr);
}

void tr_panel_draw_dot_label(const tr_gfx_t *g, cairo_t *cr,
                             double x, double y, double w,
                             tr_rgba_t dot_col, tr_rgba_t text_col,
                             const char *text, const tr_text_style_t *style) {
    tr_panel_draw_circle_dot(g, cr, x + 3.0, y + 9.0, 2.8, dot_col);
    tr_panel_draw_text_box(g, cr, text, x + 11.0, y, w - 11.0, 18.0, style, text_col);
}

void tr_panel_draw_secondary_btn(const tr_gfx_t *g, cairo_t *cr, tr_rect_t r,
                                 const char *label, bool disabled, bool hot, bool pressed,
                                 const tr_text_style_t *style, const tr_palette_t *pal) {
    tr_rgba_t bg = disabled          ? pal->btn_secondary
                 : (pressed || hot)  ? pal->btn_secondary_hover
                                     : pal->btn_secondary;
    tr_rgba_t fg = disabled ? pal->fg_muted : pal->btn_secondary_fg;
    tr_panel_fill_stroke_rounded_rect(g, cr, r.x, r.y, r.w, r.h, (double)TR_BTN_RADIUS,
                                      bg, pal->btn_secondary_border, 1.0);
    tr_panel_draw_text_box(g, cr, label, r.x, r.y, r.w, r.h, style, fg);
}

void tr_panel_draw_share_action_btn(const tr_gfx_t *g, cairo_t *cr, tr_rect_t r,
                                    const tr_text_style_t *f_btn, const tr_palette_t *pal,
                                    bool ready, bool copied, bool has_ai_cli,
                                    bool hot, bool prs) {
    const char *label = ready ? (copied ? "Copied" : "Copy link")
                      : (has_ai_cli ? "Fix with AI" : "Copy prompt for AI");
    tr_text_style_t f_center = *f_btn;
    f_center.align = TR_PANGO_ALIGN_CENTER;
    if (!ready) {
        tr_panel_draw_secondary_btn(g, cr, r, label, false, hot, prs, &f_center, pal);
        return;
    }
    tr_panel_draw_secondary_btn(g, cr, r, "", false, hot || copied, prs, &f_center, pal);
    double tw = 0.0, th = 0.0;
    tr_panel_measure_text(g, cr, label, f_btn, r.w - 30.0, &tw, &th);
    double iw = 14.0, gap = 6.0, sx = r.x + (r.w - (iw + gap + tw)) * 0.5, cy = r.y + r.h * 0.5;
    if (copied) draw_icon_check(g, cr, sx + iw * 0.5, cy, pal->accent_icon);
    else        tr_panel_draw_icon(g, cr, TR_ICON_LINK, sx + iw * 0.5, cy, 16.0, pal->fg, pal);
    tr_panel_draw_text_box(g, cr, label, sx + iw + gap, r.y, tw + 4.0, r.h, f_btn, pal->fg);
}

double tr_panel_draw_ts_btn(const tr_gfx_t *g, cairo_t *cr, tr_rect_t r,
                            const tr_text_style_t *f_btn, const tr_palette_t *pal,
                            const tr_panel_state_t *st, bool hot, bool prs) {
    bool enabled = tr_panel_share_mode(st) == TR_SHARE_TS_ACTION && !st->ts_turning_on;
    const char *label = tr_panel_ts_button_label(st);
    tr_icon_t icon = !enabled                               ? TR_ICON_POWER
                     : st->ts_state == TR_TS_STATE_MISSING ? TR_ICON_DOWNLOAD
                     : st->ts_state == TR_TS_STATE_SIGN_IN ? TR_ICON_SIGN_IN
                                                           : TR_ICON_POWER;
    double tw = 0.0, th = 0.0;
    tr_panel_measure_text(g, cr, label, f_btn, 0.0, &tw, &th);
    const double iw = 16.0, gap = 6.0, inset = 12.0;
    r.w = inset + iw + gap + tw + inset;
    tr_rgba_t bg = !enabled ? pal->btn_secondary : (hot && !prs) ? pal->accent_hover : pal->accent;
    tr_rgba_t fg = enabled ? pal->accent_fg : pal->fg_muted;
    tr_panel_fill_stroke_rounded_rect(g, cr, r.x, r.y, r.w, r.h, (double)TR_BTN_RADIUS, bg, bg, 0.0);
    tr_panel_draw_icon(g, cr, icon, r.x + inset + iw * 0.5, r.y + r.h * 0.5, iw, fg, pal);
    tr_panel_draw_text_box(g, cr, label, r.x + inset + iw + gap, r.y, tw + 4.0, r.h, f_btn, fg);
    return r.w;
}
