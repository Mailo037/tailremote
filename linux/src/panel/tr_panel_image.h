#pragma once

#include "tr_panel_view.h"

#include <stddef.h>
#include <stdint.h>

/* Custom device images: TR_DEVICE_IMAGE_SIZE square, premultiplied ARGB32, malloc'd. */

/* Decode a file and crop it to a centred square. PNG through cairo, other formats through
 * gdk-pixbuf if it is installed. Safe to call from a worker thread. */
uint8_t *tr_panel_image_load(const tr_gfx_t *g, const char *path);
uint8_t *tr_panel_image_copy(const uint8_t *pixels);
bool tr_panel_image_encode_png(const tr_gfx_t *g, const uint8_t *pixels, char **out, size_t *out_len);
void tr_panel_draw_image(const tr_gfx_t *g, cairo_t *cr, const uint8_t *pixels,
                         double x, double y, double size, double radius, double opacity);
