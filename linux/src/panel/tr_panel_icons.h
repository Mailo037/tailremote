#pragma once

#include "tr_panel_view.h"

/* 16x16 line icons. The device set matches android/assets/launcher.js and the Windows panel. */
typedef enum {
    TR_ICON_DESKTOP = 0,
    TR_ICON_LAPTOP,
    TR_ICON_GAMING,
    TR_ICON_SERVER,
    TR_ICON_TERMINAL,
    TR_ICON_HOME,
    TR_ICON_WORK,
    TR_ICON_TV,
    TR_ICON_CLOUD,
    TR_ICON_PHONE,
    TR_ICON_STUDIO,
    TR_DEVICE_ICON_COUNT,
    TR_ICON_PICTURE = TR_DEVICE_ICON_COUNT, /* custom image */
    TR_ICON_POWER,
    TR_ICON_DOWNLOAD,
    TR_ICON_SIGN_IN,
    TR_ICON_LINK,
    TR_ICON_EDIT,
    TR_ICON_COUNT,
} tr_icon_t;

const char *tr_device_icon_key(int icon); /* NULL if out of range */
int tr_device_icon_index(const char *key); /* -1 if unknown or empty */
void tr_panel_draw_icon(const tr_gfx_t *g, cairo_t *cr, tr_icon_t icon,
                        double cx, double cy, double size, tr_rgba_t col, const tr_palette_t *pal);
