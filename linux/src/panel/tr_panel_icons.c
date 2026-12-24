#include "tr_panel_icons.h"

#include <math.h>
#include <string.h>

typedef struct {
    bool filled;
    double x, y, w, h, r; /* w == 0: use path */
    const char *path;
} icon_shape_t;

typedef struct {
    const char *key;
    icon_shape_t shapes[3];
} icon_def_t;

#define RECT(X, Y, W, H, R) { true, X, Y, W, H, R, NULL }
#define FILLED(P) { true, 0, 0, 0, 0, 0, P }
#define LINES(P) { false, 0, 0, 0, 0, 0, P }

static const icon_def_t k_icons[TR_ICON_COUNT] = {
    [TR_ICON_DESKTOP] = { "desktop", { RECT(1.75, 2.5, 12.5, 8.5, 2), LINES("M5.5 13.75h5M8 11v2.75") } },
    [TR_ICON_LAPTOP] = { "laptop", { RECT(2.75, 3, 10.5, 7.5, 1.75), LINES("M1.5 12.75h13") } },
    [TR_ICON_GAMING] = { "gaming",
        { FILLED("M3.5 5.25h9a2.5 2.5 0 0 1 2.4 3.2l-.7 2.6a1.75 1.75 0 0 1-3.1.6l-1-1.3H5.9l-1 1.3"
                 "a1.75 1.75 0 0 1-3.1-.6l-.7-2.6a2.5 2.5 0 0 1 2.4-3.2Z"),
          LINES("M5.25 7.75v2M4.25 8.75h2M10.75 8h.01M12 9.25h.01") } },
    [TR_ICON_SERVER] = { "server",
        { RECT(2.25, 2.25, 11.5, 4.75, 1.5), RECT(2.25, 9, 11.5, 4.75, 1.5),
          LINES("M4.75 4.6h.01M4.75 11.4h.01M8.5 4.6h2.75M8.5 11.4h2.75") } },
    [TR_ICON_TERMINAL] = { "terminal",
        { RECT(1.75, 2.5, 12.5, 11, 2), LINES("M4.5 6.25L6.75 8L4.5 9.75M8 10h3.25") } },
    [TR_ICON_HOME] = { "home",
        { FILLED("M2.5 7.5L8 2.75L13.5 7.5v5a1.5 1.5 0 0 1-1.5 1.5H4a1.5 1.5 0 0 1-1.5-1.5Z"),
          LINES("M6.5 14v-3.5h3V14") } },
    [TR_ICON_WORK] = { "work",
        { RECT(2, 5, 12, 8.5, 2),
          LINES("M5.75 5V3.75A1.25 1.25 0 0 1 7 2.5h2a1.25 1.25 0 0 1 1.25 1.25V5M2 9h12") } },
    [TR_ICON_TV] = { "tv", { RECT(1.5, 3.25, 13, 8.75, 2), LINES("M5 14h6") } },
    [TR_ICON_CLOUD] = { "cloud",
        { FILLED("M4.75 12.75h7a2.5 2.5 0 0 0 .4-4.97a3.75 3.75 0 0 0-7.2-.93A2.75 2.75 0 0 0 4.75 12.75Z") } },
    [TR_ICON_PHONE] = { "phone", { RECT(4.25, 1.75, 7.5, 12.5, 1.8), LINES("M7 11.75h2") } },
    [TR_ICON_STUDIO] = { "studio", { RECT(2, 2.75, 12, 10.5, 2), LINES("M6.75 6.25L10.5 8l-3.75 1.75Z") } },
    [TR_ICON_PICTURE] = { NULL,
        { RECT(2.5, 2.5, 11, 11, 1.75), LINES("M2.75 11.25L6 8l2.5 2.5l1.75-1.75l3 3M6 5.75h.01") } },
    [TR_ICON_POWER] = { NULL, { LINES("M8 2v5.25M4.9 4.1a5 5 0 1 0 6.2 0") } },
    [TR_ICON_DOWNLOAD] = { NULL, { LINES("M8 2.5v7.5M4.75 7L8 10.25L11.25 7M3 13.25h10") } },
    [TR_ICON_SIGN_IN] = { NULL,
        { LINES("M9.75 2.5h2.25a1.5 1.5 0 0 1 1.5 1.5v8a1.5 1.5 0 0 1-1.5 1.5H9.75M2.5 8h7"
                "M6.75 5.25L9.5 8l-2.75 2.75") } },
    [TR_ICON_LINK] = { NULL,
        { LINES("M6.5 9.5l3-3M7.5 4.75l1-1a2.65 2.65 0 0 1 3.75 3.75l-1 1"
                "M8.5 11.25l-1 1a2.65 2.65 0 0 1-3.75-3.75l1-1") } },
    [TR_ICON_EDIT] = { NULL,
        { FILLED("M10.1 3.15l2.75 2.75L6.25 12.5H3.5V9.75Z"), LINES("M8.6 4.65l2.75 2.75") } },
};

const char *tr_device_icon_key(int icon) {
    return icon >= 0 && icon < TR_DEVICE_ICON_COUNT ? k_icons[icon].key : NULL;
}

int tr_device_icon_index(const char *key) {
    for (int i = 0; key && key[0] && i < TR_DEVICE_ICON_COUNT; ++i) {
        if (strcmp(k_icons[i].key, key) == 0) return i;
    }
    return -1;
}

/* Locale-independent; "3.1.6" reads as 3.1 followed by .6 like in SVG. */
static double read_number(const char **s) {
    const char *p = *s;
    while (*p == ' ' || *p == ',') ++p;
    double sign = 1.0, v = 0.0, scale = 1.0;
    if (*p == '-') {
        sign = -1.0;
        ++p;
    }
    while (*p >= '0' && *p <= '9') v = v * 10.0 + (*p++ - '0');
    if (*p == '.') {
        for (++p; *p >= '0' && *p <= '9'; ++p) v += (*p - '0') * (scale *= 0.1);
    }
    *s = p;
    return sign * v;
}

/* Circular SVG arc from (x0, y0) to (x1, y1) as a cairo arc. */
static void arc_to(const tr_gfx_t *g, cairo_t *cr, double x0, double y0, double r,
                   bool large, bool sweep, double x1, double y1) {
    double hx = (x0 - x1) * 0.5, hy = (y0 - y1) * 0.5;
    double half2 = hx * hx + hy * hy;
    if (half2 <= 0.0) return;
    if (r * r < half2) r = sqrt(half2);
    double k = sqrt((r * r - half2) / half2);
    if (large == sweep) k = -k;
    double cx = (x0 + x1) * 0.5 + k * hy;
    double cy = (y0 + y1) * 0.5 - k * hx;
    double a0 = atan2(y0 - cy, x0 - cx), a1 = atan2(y1 - cy, x1 - cx);
    if (sweep) g->arc(cr, cx, cy, r, a0, a1);
    else       g->arc_negative(cr, cx, cy, r, a0, a1);
}

/* Minimal SVG path reader for the commands used above (M L H V A Z, absolute and relative). */
static void append_path(const tr_gfx_t *g, cairo_t *cr, const char *p) {
    double x = 0.0, y = 0.0;
    while (*p) {
        const char c = *p++;
        const bool rel = c >= 'a';
        const double bx = rel ? x : 0.0, by = rel ? y : 0.0;
        switch (rel ? c - 32 : c) {
        case 'M':
            x = bx + read_number(&p);
            y = by + read_number(&p);
            g->move_to(cr, x, y);
            break;
        case 'L':
            x = bx + read_number(&p);
            y = by + read_number(&p);
            g->line_to(cr, x, y);
            break;
        case 'H':
            x = bx + read_number(&p);
            g->line_to(cr, x, y);
            break;
        case 'V':
            y = by + read_number(&p);
            g->line_to(cr, x, y);
            break;
        case 'A': {
            double r = read_number(&p);
            (void)read_number(&p); /* ry == rx */
            (void)read_number(&p); /* rotation has no effect on circles */
            bool large = read_number(&p) != 0.0;
            bool sweep = read_number(&p) != 0.0;
            double nx = bx + read_number(&p);
            double ny = by + read_number(&p);
            arc_to(g, cr, x, y, r, large, sweep, nx, ny);
            x = nx;
            y = ny;
            break;
        }
        case 'Z':
            g->close_path(cr);
            break;
        default:
            break;
        }
    }
}

void tr_panel_draw_icon(const tr_gfx_t *g, cairo_t *cr, tr_icon_t icon,
                        double cx, double cy, double size, tr_rgba_t col, const tr_palette_t *pal) {
    if (icon < 0 || icon >= TR_ICON_COUNT) return;
    g->save(cr);
    g->translate(cr, cx - size * 0.5, cy - size * 0.5);
    g->scale(cr, size / 16.0, size / 16.0);
    g->set_line_width(cr, 1.35);
    g->set_line_cap(cr, TR_CAIRO_LINE_CAP_ROUND);
    g->set_line_join(cr, TR_CAIRO_LINE_JOIN_ROUND);
    for (int i = 0; i < 3; ++i) {
        const icon_shape_t *s = &k_icons[icon].shapes[i];
        if (s->w <= 0.0 && !s->path) break;
        g->new_path(cr);
        if (s->w > 0.0) tr_panel_path_rounded_rect(g, cr, s->x, s->y, s->w, s->h, s->r);
        else            append_path(g, cr, s->path);
        if (s->filled) {
            tr_panel_set_color(g, cr, tr_panel_rgba_with_alpha(col, col.a * (pal->is_light ? 0.20 : 0.26)));
            g->fill_preserve(cr);
        }
        tr_panel_set_color(g, cr, col);
        g->stroke(cr);
    }
    g->restore(cr);
}
