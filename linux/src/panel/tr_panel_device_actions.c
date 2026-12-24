/* Device menu, device editor and custom image picker. */
#include "tr_panel_child.h"
#include "tr_panel_icons.h"
#include "tr_panel_image.h"
#include "tr_panel_internal.h"
#include "tr_proc.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { IMAGE_BYTES = TR_DEVICE_IMAGE_SIZE * TR_DEVICE_IMAGE_SIZE * 4, KEY_UP = 103, KEY_DOWN = 108 };

static const char *picker_tool(void) {
    bool kde = tr_panel_detect_desktop_env(getenv("XDG_CURRENT_DESKTOP"), NULL) == TR_DESKTOP_KDE;
    const char *first = kde ? "kdialog" : "zenity", *second = kde ? "zenity" : "kdialog";
    return tr_proc_find_in_path(first) ? first : tr_proc_find_in_path(second) ? second : NULL;
}

void tr_panel_load_devices(tr_wl_panel_t *p) {
    p->devices.memory_only = p->cfg.fuzz_steps > 0;
    p->state.devices = &p->devices;
    if (!tr_device_customs_load(&p->devices)) return;
    for (size_t i = 0; i < p->devices.count; ++i) {
        tr_device_custom_t *c = &p->devices.items[i];
        char path[PATH_MAX];
        if (!c->pixels && tr_device_image_path(c->image, path, sizeof(path))) {
            c->pixels = tr_panel_image_load(&p->gfx, path);
        }
    }
}

static void overlays_changed(tr_wl_panel_t *p) {
    tr_panel_relayout(p);
    tr_panel_refresh_hover(p);
}

static void close_menu(tr_wl_panel_t *p) {
    p->state.menu_open = false;
    overlays_changed(p);
}

static void close_editor(tr_wl_panel_t *p) {
    if (p->picker_active) atomic_store(&p->picker_cancel, true);
    p->repeat_key = 0;
    tr_panel_close_editor(&p->state);
    overlays_changed(p);
}

static void open_editor(tr_wl_panel_t *p, const tr_panel_peer_t *peer) {
    p->state.has_image_picker = picker_tool() != NULL;
    tr_panel_keyboard_reset_compose(&p->keymap);
    tr_panel_open_editor(&p->state, peer);
    overlays_changed(p);
}

void tr_panel_open_peer_menu(tr_wl_panel_t *p, int peer_index, bool at_pointer) {
    if (p->state.editor_open || p->state.update_sheet_open) return;
    p->state.port_editing = false;
    p->state.port_err = false;
    if (at_pointer) tr_panel_open_menu_at_point(&p->state, peer_index, p->ptr_x, p->ptr_y);
    else            tr_panel_open_menu_at_button(&p->state, &p->layout, peer_index, p->scroll_y);
    overlays_changed(p);
}

/* --- Custom image picker --- */

static void *picker_worker(void *arg) {
    tr_wl_panel_t *p = (tr_wl_panel_t *)arg;
    const char *tool = picker_tool();
    const char *home = getenv("HOME");
    const char *zenity[] = { "zenity", "--file-selection", "--title=Custom image",
                             "--file-filter=Images | *.png *.jpg *.jpeg *.webp *.bmp *.gif *.ico", NULL };
    const char *kdialog[] = { "kdialog", "--title", "Custom image", "--getopenfilename", home ? home : "/",
                              "Images (*.png *.jpg *.jpeg *.webp *.bmp *.gif *.ico)", NULL };
    tr_panel_child_t c;
    if (tool && tr_panel_child_start(&c, strcmp(tool, "zenity") == 0 ? zenity : kdialog, false) &&
        tr_panel_child_wait(&c, -1, &p->picker_cancel) == 0 && c.out[0]) {
        c.out[strcspn(c.out, "\n")] = '\0';
        p->picker_pixels = tr_panel_image_load(&p->gfx, c.out);
        p->picker_failed = !p->picker_pixels;
    }
    atomic_store(&p->picker_done, true);
    tr_panel_wake_loop(p);
    return NULL;
}

static void start_picker(tr_wl_panel_t *p) {
    if (p->picker_active || p->cfg.fuzz_steps > 0) return;
    atomic_store(&p->picker_done, false);
    atomic_store(&p->picker_cancel, false);
    p->picker_pixels = NULL;
    p->picker_failed = false;
    snprintf(p->picker_key, sizeof(p->picker_key), "%s", tr_panel_peer_key(&p->state.editor_peer));
    p->picker_active = pthread_create(&p->picker_thread, NULL, picker_worker, p) == 0;
}

void tr_panel_poll_image_picker(tr_wl_panel_t *p) {
    if (!p->picker_active || !atomic_load(&p->picker_done)) return;
    pthread_join(p->picker_thread, NULL);
    p->picker_active = false;
    tr_panel_state_t *st = &p->state;
    /* The editor may have been closed or opened for another device in the meantime. */
    if (st->editor_open && !atomic_load(&p->picker_cancel) &&
        strcmp(p->picker_key, tr_panel_peer_key(&st->editor_peer)) == 0) {
        if (p->picker_pixels) {
            free(st->editor_image);
            st->editor_image = p->picker_pixels;
            p->picker_pixels = NULL;
            st->editor_icon = TR_DEVICE_ICON_COUNT;
            st->editor_icon_touched = true;
        } else if (p->picker_failed) {
            tr_panel_show_toast(p, "This image could not be opened", 2200);
        }
        tr_panel_relayout(p);
    }
    free(p->picker_pixels);
    p->picker_pixels = NULL;
}

void tr_panel_cleanup_devices(tr_wl_panel_t *p) {
    if (p->picker_active) {
        atomic_store(&p->picker_cancel, true);
        pthread_join(p->picker_thread, NULL);
        p->picker_active = false;
        free(p->picker_pixels);
        p->picker_pixels = NULL;
    }
    tr_panel_close_editor(&p->state);
    tr_panel_keyboard_destroy(&p->keymap);
    p->state.devices = NULL;
    tr_device_customs_free(&p->devices);
}

/* --- Editor --- */

static bool store_editor(tr_wl_panel_t *p) {
    tr_panel_state_t *st = &p->state;
    const tr_panel_peer_t *peer = &st->editor_peer;
    const tr_device_custom_t *cur = tr_device_customs_find(&p->devices, peer->id, peer->dns);

    char name[TR_TEXT_EDIT_CAP];
    (void)tr_text_edit_trimmed(&st->editor_name, name, sizeof(name));
    if (strcmp(name, peer->hostname) == 0) name[0] = '\0';

    const char *icon = "";
    char image[32] = { 0 };
    uint8_t *pixels = NULL;
    bool new_image = false;
    if (st->editor_icon == TR_DEVICE_ICON_COUNT && st->editor_image) {
        pixels = tr_panel_image_copy(st->editor_image);
        if (!pixels) return false;
        if (cur && cur->image[0] && cur->pixels && memcmp(cur->pixels, pixels, IMAGE_BYTES) == 0) {
            snprintf(image, sizeof(image), "%s", cur->image);
        } else if (!p->devices.memory_only) {
            char *png = NULL;
            size_t len = 0;
            new_image = tr_panel_image_encode_png(&p->gfx, pixels, &png, &len) &&
                        tr_device_image_store(png, len, image, sizeof(image));
            free(png);
            if (!new_image) {
                free(pixels);
                return false;
            }
        }
    } else if (st->editor_icon_touched || (cur && cur->icon[0])) {
        icon = tr_device_icon_key(st->editor_icon); /* an automatic icon stays automatic otherwise */
    } else if (cur) {
        snprintf(image, sizeof(image), "%s", cur->image); /* image that could not be shown */
    }

    if (!cur && !name[0] && !icon[0] && !pixels) return true;
    char key[256];
    snprintf(key, sizeof(key), "%s", cur ? cur->key : tr_panel_peer_key(peer));
    bool ok = tr_device_customs_put(&p->devices, key, name, icon, image, pixels);
    if (!ok && new_image) tr_device_image_remove(image);
    return ok;
}

static void save_editor(tr_wl_panel_t *p) {
    if (!store_editor(p)) {
        tr_panel_show_toast(p, "Could not save this device", 2200);
        return;
    }
    close_editor(p);
}

static void reset_editor(tr_wl_panel_t *p) {
    const tr_panel_peer_t *peer = &p->state.editor_peer;
    const tr_device_custom_t *cur = tr_device_customs_find(&p->devices, peer->id, peer->dns);
    char key[256] = { 0 };
    if (cur) snprintf(key, sizeof(key), "%s", cur->key);
    if (cur && !tr_device_customs_put(&p->devices, key, "", "", "", NULL)) {
        tr_panel_show_toast(p, "Could not save this device", 2200);
        return;
    }
    close_editor(p);
}

/* --- Input --- */

static void choose_menu_item(tr_wl_panel_t *p, int index) {
    tr_menu_item_t items[TR_MENU_MAX_ITEMS];
    const tr_panel_peer_t peer = p->state.menu_peer;
    size_t n = tr_panel_menu_items(&peer, items);
    if (index < 0 || (size_t)index >= n) return;
    close_menu(p);
    switch (items[index]) {
    case TR_MENU_ACTION: {
        int row = tr_panel_find_peer(&p->state, &peer);
        if (row >= 0) tr_panel_action_peer_click(p, row);
        else          tr_panel_show_toast(p, "This device is no longer available", 2000);
        break;
    }
    case TR_MENU_COPY_LINK:
        tr_panel_action_copy_peer_url(p, &peer);
        break;
    case TR_MENU_EDIT:
        open_editor(p, &peer);
        break;
    }
}

bool tr_panel_device_click(tr_wl_panel_t *p, tr_hit_t hit) {
    switch (hit.kind) {
    case TR_HIT_PEER_MORE:       tr_panel_open_peer_menu(p, hit.peer_index, false); return true;
    case TR_HIT_MENU_ITEM:       choose_menu_item(p, hit.peer_index); return true;
    case TR_HIT_MENU_BACKDROP:   close_menu(p); return true;
    case TR_HIT_EDITOR_BACKDROP:
    case TR_HIT_EDITOR_CANCEL:   close_editor(p); return true;
    case TR_HIT_EDITOR_SAVE:     save_editor(p); return true;
    case TR_HIT_EDITOR_RESET:    reset_editor(p); return true;
    case TR_HIT_EDITOR_FIELD:    tr_text_edit_end(&p->state.editor_name); return true;
    case TR_HIT_EDITOR_ICON:
        if (hit.peer_index == TR_DEVICE_ICON_COUNT && p->state.has_image_picker) {
            start_picker(p);
        } else {
            p->state.editor_icon = hit.peer_index;
            p->state.editor_icon_touched = true;
        }
        return true;
    case TR_HIT_MENU_CARD:
    case TR_HIT_EDITOR_CARD:     return true;
    default:                     return false;
    }
}

static void menu_key(tr_wl_panel_t *p, uint32_t key) {
    int n = (int)p->layout.menu_item_count;
    int at = p->hovered.kind == TR_HIT_MENU_ITEM ? p->hovered.peer_index : -1;
    if (key == TR_KEY_ESC) {
        close_menu(p);
    } else if (key == KEY_DOWN || key == KEY_UP) {
        int next = key == KEY_DOWN ? at + 1 : (at < 0 ? n - 1 : at - 1 + n);
        p->hovered = (tr_hit_t){ TR_HIT_MENU_ITEM, next % n };
        p->dirty = true;
    } else if ((key == TR_KEY_ENTER || key == TR_KEY_KPENTER) && at >= 0) {
        choose_menu_item(p, at);
    }
}

/* Returns true if holding the key should repeat it. */
static bool editor_key(tr_wl_panel_t *p, uint32_t key) {
    tr_text_edit_t *e = &p->state.editor_name;
    tr_key_input_t in = tr_panel_keyboard_press(&p->keymap, key);
    p->dirty = true;
    switch (in.act) {
    case TR_KEY_ACT_ENTER:      save_editor(p); return false;
    case TR_KEY_ACT_ESCAPE:     close_editor(p); return false;
    case TR_KEY_ACT_SELECT_ALL: tr_text_edit_select_all(e); return false;
    case TR_KEY_ACT_HOME:       tr_text_edit_home(e); return false;
    case TR_KEY_ACT_END:        tr_text_edit_end(e); return false;
    case TR_KEY_ACT_TEXT:       (void)tr_text_edit_insert(e, in.text); return true;
    case TR_KEY_ACT_BACKSPACE:  (void)tr_text_edit_backspace(e); return true;
    case TR_KEY_ACT_DELETE:     (void)tr_text_edit_delete(e); return true;
    case TR_KEY_ACT_LEFT:       tr_text_edit_move(e, -1); return true;
    case TR_KEY_ACT_RIGHT:      tr_text_edit_move(e, 1); return true;
    default:                    return false;
    }
}

bool tr_panel_device_key(tr_wl_panel_t *p, uint32_t key) {
    if (p->state.menu_open) {
        menu_key(p, key);
        return true;
    }
    if (!p->state.editor_open) return false;
    bool repeats = editor_key(p, key);
    if (repeats && p->repeat_rate > 0 && p->cfg.fuzz_steps == 0) {
        p->repeat_key = key;
        p->repeat_next_ms = tr_panel_monotonic_ms() + p->repeat_delay;
    }
    return true;
}

void tr_panel_poll_key_repeat(tr_wl_panel_t *p, int64_t now) {
    if (!p->repeat_key || now < p->repeat_next_ms) return;
    if (!p->state.editor_open || p->repeat_rate <= 0) {
        p->repeat_key = 0;
        return;
    }
    (void)editor_key(p, p->repeat_key);
    p->repeat_next_ms = now + 1000 / p->repeat_rate;
}
