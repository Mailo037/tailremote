/* Geometry, hit testing and open/close state of the device menu and the device editor. */
#include "tr_panel_icons.h"
#include "tr_panel_image.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum {
    MENU_W = 164,
    MENU_ITEM_H = 32,
    MENU_PAD = 6,
    MENU_EDGE_GAP = 8,
    EDITOR_W = 320,
    EDITOR_H = 244,
    EDITOR_PAD = 16,
    EDITOR_GAP = 12, /* between the field, the icon grid and the buttons */
    EDITOR_TILE = 43,
    EDITOR_TILE_GAP = 6,
    EDITOR_COLUMNS = 6,
};

size_t tr_panel_menu_items(const tr_panel_peer_t *peer, tr_menu_item_t out[TR_MENU_MAX_ITEMS]) {
    size_t n = 0;
    if ((peer->online && peer->url[0]) || (!peer->online && peer->can_wake)) out[n++] = TR_MENU_ACTION;
    if (peer->url[0]) out[n++] = TR_MENU_COPY_LINK;
    out[n++] = TR_MENU_EDIT;
    return n;
}

const char *tr_panel_peer_action_label(const tr_panel_peer_t *peer) {
    return !peer->online ? "Wake" : peer->viewing ? "Show" : "Connect";
}

static void open_menu(tr_panel_state_t *st, int peer_index, double x, double y, double flip_y) {
    if (peer_index < 0 || (size_t)peer_index >= st->peer_count) return;
    st->menu_peer = st->peers[peer_index];
    st->menu_x = x;
    st->menu_y = y;
    st->menu_flip_y = flip_y;
    st->menu_open = true;
}

void tr_panel_open_menu_at_button(tr_panel_state_t *st, const tr_layout_t *l, int peer_index, double scroll_y) {
    if (peer_index < 0 || (size_t)peer_index >= st->peer_count) return;
    const tr_panel_peer_t *peer = &st->peers[peer_index];
    tr_rect_t row = tr_panel_peer_row_rect(l, (size_t)peer_index, scroll_y);
    tr_rect_t more = tr_panel_peer_more_btn_rect(&row, peer->online || peer->can_wake);
    open_menu(st, peer_index, more.x + more.w - MENU_W, more.y + more.h + 4.0, more.y - 4.0);
}

void tr_panel_open_menu_at_point(tr_panel_state_t *st, int peer_index, double x, double y) {
    open_menu(st, peer_index, x, y, y);
}

void tr_panel_close_editor(tr_panel_state_t *st) {
    st->editor_open = false;
    free(st->editor_image);
    st->editor_image = NULL;
}

void tr_panel_open_editor(tr_panel_state_t *st, const tr_panel_peer_t *peer) {
    tr_panel_peer_t copy = *peer; /* may point into st */
    tr_panel_close_editor(st);
    st->menu_open = false;
    st->editor_peer = copy;
    const tr_device_custom_t *c = tr_device_customs_find(st->devices, copy.id, copy.dns);
    tr_text_edit_set(&st->editor_name, tr_panel_peer_label(st, &copy), true);
    st->editor_image = c ? tr_panel_image_copy(c->pixels) : NULL;
    int icon = st->editor_image ? TR_DEVICE_ICON_COUNT : c ? tr_device_icon_index(c->icon) : -1;
    st->editor_icon = icon >= 0 ? icon : copy.is_desktop ? TR_ICON_DESKTOP : TR_ICON_LAPTOP;
    st->editor_icon_touched = false;
    st->editor_can_reset = c != NULL;
    st->editor_open = true;
}

void tr_panel_layout_device_overlays(const tr_panel_state_t *st, tr_layout_t *l) {
    if (st->menu_open) {
        tr_menu_item_t items[TR_MENU_MAX_ITEMS];
        l->menu_item_count = tr_panel_menu_items(&st->menu_peer, items);
        double h = (double)l->menu_item_count * MENU_ITEM_H + 2.0 * MENU_PAD;
        double x = fmin(st->menu_x, (double)l->width - MENU_W - MENU_EDGE_GAP);
        double y = st->menu_y;
        if (y + h > (double)l->height - MENU_EDGE_GAP) y = st->menu_flip_y - h;
        x = floor(fmax(x, MENU_EDGE_GAP));
        y = floor(fmax(y, MENU_EDGE_GAP));
        l->menu_card = (tr_rect_t){ x, y, MENU_W, h };
        for (size_t i = 0; i < l->menu_item_count; ++i) {
            l->menu_items[i] = (tr_rect_t){ x + MENU_PAD, y + MENU_PAD + (double)i * MENU_ITEM_H,
                                            MENU_W - 2.0 * MENU_PAD, MENU_ITEM_H };
        }
    }
    if (st->editor_open) {
        double x = floor(l->content_x + (l->content_w - EDITOR_W) * 0.5);
        double y = floor(l->content_y + (l->content_h - EDITOR_H) * 0.5);
        double left = x + EDITOR_PAD, inner = EDITOR_W - 2.0 * EDITOR_PAD;
        l->editor_card = (tr_rect_t){ x, y, EDITOR_W, EDITOR_H };
        l->editor_field = (tr_rect_t){ left, y + 44.0, inner, TR_CONTROL_H };
        double grid_y = l->editor_field.y + TR_CONTROL_H + EDITOR_GAP;
        l->editor_tile_count = TR_DEVICE_ICON_COUNT;
        if (st->has_image_picker || st->editor_image) l->editor_tile_count++;
        for (size_t i = 0; i < l->editor_tile_count; ++i) {
            l->editor_tiles[i] = (tr_rect_t){
                left + (double)(i % EDITOR_COLUMNS) * (EDITOR_TILE + EDITOR_TILE_GAP),
                grid_y + (double)(i / EDITOR_COLUMNS) * (EDITOR_TILE + EDITOR_TILE_GAP),
                EDITOR_TILE, EDITOR_TILE
            };
        }
        double btn_y = grid_y + 2.0 * EDITOR_TILE + EDITOR_TILE_GAP + EDITOR_GAP;
        l->editor_save = (tr_rect_t){ left + inner - 86.0, btn_y, 86.0, TR_CONTROL_H };
        l->editor_cancel = (tr_rect_t){ l->editor_save.x - 6.0 - 86.0, btn_y, 86.0, TR_CONTROL_H };
        if (st->editor_can_reset) l->editor_reset = (tr_rect_t){ left, btn_y, 104.0, TR_CONTROL_H };
    }
}

bool tr_panel_hit_device_overlays(const tr_layout_t *l, const tr_panel_state_t *st,
                                  double x, double y, tr_hit_t *out) {
    *out = (tr_hit_t){ TR_HIT_NONE, -1 };
    if (st->editor_open) {
        for (size_t i = 0; i < l->editor_tile_count; ++i) {
            if (tr_panel_rect_contains(l->editor_tiles[i], x, y)) {
                *out = (tr_hit_t){ TR_HIT_EDITOR_ICON, (int)i };
                return true;
            }
        }
        out->kind = tr_panel_rect_contains(l->editor_save, x, y)     ? TR_HIT_EDITOR_SAVE
                    : tr_panel_rect_contains(l->editor_cancel, x, y) ? TR_HIT_EDITOR_CANCEL
                    : st->editor_can_reset && tr_panel_rect_contains(l->editor_reset, x, y)
                        ? TR_HIT_EDITOR_RESET
                    : tr_panel_rect_contains(l->editor_field, x, y) ? TR_HIT_EDITOR_FIELD
                    : tr_panel_rect_contains(l->editor_card, x, y)  ? TR_HIT_EDITOR_CARD
                                                                    : TR_HIT_EDITOR_BACKDROP;
        return true;
    }
    if (st->menu_open) {
        for (size_t i = 0; i < l->menu_item_count; ++i) {
            if (tr_panel_rect_contains(l->menu_items[i], x, y)) {
                *out = (tr_hit_t){ TR_HIT_MENU_ITEM, (int)i };
                return true;
            }
        }
        out->kind = tr_panel_rect_contains(l->menu_card, x, y) ? TR_HIT_MENU_CARD : TR_HIT_MENU_BACKDROP;
        return true;
    }
    return false;
}
