#include "tr_panel_image.h"

#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    SIZE = TR_DEVICE_IMAGE_SIZE,
    STRIDE = SIZE * 4,
    MAX_SOURCE_SIDE = 16384,
    MAX_SOURCE_PIXELS = 64 * 1000 * 1000,
};

static bool source_size_ok(long long w, long long h) {
    return w > 0 && h > 0 && w <= MAX_SOURCE_SIDE && h <= MAX_SOURCE_SIDE && w * h <= MAX_SOURCE_PIXELS;
}

/* Scale the centred square of `src` to SIZE x SIZE. */
static uint8_t *crop_square(const tr_gfx_t *g, cairo_surface_t *src) {
    int w = g->image_surface_get_width(src), h = g->image_surface_get_height(src);
    if (!source_size_ok(w, h)) return NULL;
    uint8_t *out = (uint8_t *)calloc(SIZE, STRIDE);
    if (!out) return NULL;
    cairo_surface_t *dst =
        g->image_surface_create_for_data(out, TR_CAIRO_FORMAT_ARGB32, SIZE, SIZE, STRIDE);
    cairo_t *cr = g->create(dst);
    double side = w < h ? w : h;
    g->scale(cr, SIZE / side, SIZE / side);
    g->set_source_surface(cr, src, -(w - side) * 0.5, -(h - side) * 0.5);
    /* Stored images already have the final size and must not get softer with every load. */
    if (w != SIZE || h != SIZE) g->pattern_set_filter(g->get_source(cr), TR_CAIRO_FILTER_BEST);
    g->paint(cr);
    g->destroy(cr);
    g->surface_flush(dst);
    bool ok = g->surface_status(dst) == TR_CAIRO_STATUS_SUCCESS;
    g->surface_destroy(dst);
    if (!ok) {
        free(out);
        return NULL;
    }
    return out;
}

static uint8_t *load_png(const tr_gfx_t *g, const char *path) {
    cairo_surface_t *src = g->image_surface_create_from_png(path);
    if (!src) return NULL;
    uint8_t *out = g->surface_status(src) == TR_CAIRO_STATUS_SUCCESS ? crop_square(g, src) : NULL;
    g->surface_destroy(src);
    return out;
}

typedef struct _GdkPixbuf GdkPixbuf;

static uint8_t *load_pixbuf(const tr_gfx_t *g, const char *path) {
    /* Never closed: GObject types registered by the library must stay valid. */
    void *h = dlopen("libgdk_pixbuf-2.0.so.0", RTLD_LAZY | RTLD_LOCAL | RTLD_NODELETE);
    if (!h) return NULL;
    void *(*file_info)(const char *, int *, int *);
    GdkPixbuf *(*from_file)(const char *, int, int, int, void **);
    GdkPixbuf *(*orient)(GdkPixbuf *);
    int (*get_width)(const GdkPixbuf *), (*get_height)(const GdkPixbuf *);
    int (*get_rowstride)(const GdkPixbuf *), (*get_channels)(const GdkPixbuf *);
    const uint8_t *(*read_pixels)(const GdkPixbuf *);
    void (*unref)(void *);
    void *sym[9] = {
        dlsym(h, "gdk_pixbuf_get_file_info"), dlsym(h, "gdk_pixbuf_new_from_file_at_scale"),
        dlsym(h, "gdk_pixbuf_apply_embedded_orientation"), dlsym(h, "gdk_pixbuf_get_width"),
        dlsym(h, "gdk_pixbuf_get_height"), dlsym(h, "gdk_pixbuf_get_rowstride"),
        dlsym(h, "gdk_pixbuf_get_n_channels"), dlsym(h, "gdk_pixbuf_read_pixels"),
        dlsym(h, "g_object_unref"),
    };
    uint8_t *out = NULL;
    bool have_all = true;
    for (size_t i = 0; i < 9; ++i) have_all = have_all && sym[i];
    if (have_all) {
        memcpy(&file_info, &sym[0], sizeof(void *));
        memcpy(&from_file, &sym[1], sizeof(void *));
        memcpy(&orient, &sym[2], sizeof(void *));
        memcpy(&get_width, &sym[3], sizeof(void *));
        memcpy(&get_height, &sym[4], sizeof(void *));
        memcpy(&get_rowstride, &sym[5], sizeof(void *));
        memcpy(&get_channels, &sym[6], sizeof(void *));
        memcpy(&read_pixels, &sym[7], sizeof(void *));
        memcpy(&unref, &sym[8], sizeof(void *));

        int w = 0, ht = 0;
        GdkPixbuf *pb = NULL;
        if (file_info(path, &w, &ht) && source_size_ok(w, ht)) {
            /* Decode near the final size: the shorter side becomes 2x, the other keeps the ratio. */
            pb = w < ht ? from_file(path, SIZE * 2, -1, 1, NULL) : from_file(path, -1, SIZE * 2, 1, NULL);
        }
        GdkPixbuf *img = pb ? orient(pb) : NULL;
        if (img) {
            int ch = get_channels(img), rs = get_rowstride(img);
            const uint8_t *px = read_pixels(img);
            w = get_width(img);
            ht = get_height(img);
            cairo_surface_t *src = (ch == 3 || ch == 4) && source_size_ok(w, ht)
                                       ? g->image_surface_create(TR_CAIRO_FORMAT_ARGB32, w, ht)
                                       : NULL;
            if (src && px && g->surface_status(src) == TR_CAIRO_STATUS_SUCCESS) {
                uint8_t *data = g->image_surface_get_data(src);
                int stride = g->image_surface_get_stride(src);
                for (int y = 0; y < ht; ++y) {
                    uint32_t *d = (uint32_t *)(void *)(data + (size_t)y * (size_t)stride);
                    const uint8_t *s = px + (size_t)y * (size_t)rs;
                    for (int x = 0; x < w; ++x, s += ch) {
                        uint32_t a = ch == 4 ? s[3] : 255u;
                        d[x] = a << 24 | (s[0] * a + 127u) / 255u << 16 |
                               (s[1] * a + 127u) / 255u << 8 | (s[2] * a + 127u) / 255u;
                    }
                }
                g->surface_mark_dirty(src);
                out = crop_square(g, src);
            }
            if (src) g->surface_destroy(src);
            unref(img);
        }
        if (pb) unref(pb);
    }
    dlclose(h);
    return out;
}

uint8_t *tr_panel_image_load(const tr_gfx_t *g, const char *path) {
    if (!g || !path || !path[0]) return NULL;
    FILE *f = fopen(path, "rbe");
    if (!f) return NULL;
    uint8_t head[24];
    size_t n = fread(head, 1, sizeof(head), f);
    fclose(f);
    if (n == sizeof(head) && memcmp(head, "\x89PNG\r\n\x1a\n", 8) == 0) {
        /* Check the size in the header before cairo allocates the whole image. */
        long long w = (long long)head[16] << 24 | head[17] << 16 | head[18] << 8 | head[19];
        long long h = (long long)head[20] << 24 | head[21] << 16 | head[22] << 8 | head[23];
        return source_size_ok(w, h) ? load_png(g, path) : NULL;
    }
    return load_pixbuf(g, path);
}

uint8_t *tr_panel_image_copy(const uint8_t *pixels) {
    uint8_t *out = pixels ? (uint8_t *)malloc(SIZE * STRIDE) : NULL;
    if (out) memcpy(out, pixels, SIZE * STRIDE);
    return out;
}

typedef struct {
    char *data;
    size_t len;
    size_t cap;
} png_buf_t;

static int write_png_chunk(void *closure, const unsigned char *data, unsigned int len) {
    png_buf_t *b = (png_buf_t *)closure;
    if (b->len + len > b->cap) {
        size_t cap = (b->len + len) * 2;
        char *grown = (char *)realloc(b->data, cap);
        if (!grown) return TR_CAIRO_STATUS_WRITE_ERROR;
        b->data = grown;
        b->cap = cap;
    }
    memcpy(b->data + b->len, data, len);
    b->len += len;
    return TR_CAIRO_STATUS_SUCCESS;
}

/* cairo needs a mutable pointer but only reads the pixels. */
static cairo_surface_t *wrap_pixels(const tr_gfx_t *g, const uint8_t *pixels) {
    return g->image_surface_create_for_data((unsigned char *)(uintptr_t)pixels,
                                            TR_CAIRO_FORMAT_ARGB32, SIZE, SIZE, STRIDE);
}

bool tr_panel_image_encode_png(const tr_gfx_t *g, const uint8_t *pixels, char **out, size_t *out_len) {
    if (!pixels) return false;
    png_buf_t b = { NULL, 0, 0 };
    cairo_surface_t *surf = wrap_pixels(g, pixels);
    int status = g->surface_write_to_png_stream(surf, write_png_chunk, &b);
    g->surface_destroy(surf);
    if (status != TR_CAIRO_STATUS_SUCCESS || b.len == 0) {
        free(b.data);
        return false;
    }
    *out = b.data;
    *out_len = b.len;
    return true;
}

void tr_panel_draw_image(const tr_gfx_t *g, cairo_t *cr, const uint8_t *pixels,
                         double x, double y, double size, double radius, double opacity) {
    cairo_surface_t *surf = wrap_pixels(g, pixels);
    g->save(cr);
    tr_panel_path_rounded_rect(g, cr, x, y, size, size, radius);
    g->clip(cr);
    g->translate(cr, x, y);
    g->scale(cr, size / SIZE, size / SIZE);
    g->set_source_surface(cr, surf, 0.0, 0.0);
    g->paint_with_alpha(cr, opacity);
    g->restore(cr);
    g->surface_destroy(surf);
}
