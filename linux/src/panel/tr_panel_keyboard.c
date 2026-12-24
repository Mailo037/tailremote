#include "tr_panel_keyboard.h"

#include <dlfcn.h>
#include <stdlib.h>
#include <string.h>

enum {
    KEY_CODE_ESC = 1, KEY_CODE_BACKSPACE = 14, KEY_CODE_ENTER = 28, KEY_CODE_A = 30,
    KEY_CODE_KPENTER = 96, KEY_CODE_HOME = 102, KEY_CODE_LEFT = 105, KEY_CODE_RIGHT = 106,
    KEY_CODE_END = 107, KEY_CODE_DELETE = 111,
    MOD_SHIFT = 1u << 0, MOD_CTRL = 1u << 2, MOD_ALT = 1u << 3, MOD_SUPER = 1u << 6,
    COMPOSE_COMPOSING = 1, COMPOSE_COMPOSED = 2, COMPOSE_CANCELLED = 3,
};

static bool sym(const tr_panel_keyboard_t *kb, void *fn, const char *name) {
    void *p = dlsym(kb->xkb.api.dl_handle, name);
    memcpy(fn, &p, sizeof(p));
    return p != NULL;
}

static void free_compose(tr_panel_keyboard_t *kb) {
    void (*state_unref)(void *), (*table_unref)(void *);
    if (kb->compose_state && sym(kb, &state_unref, "xkb_compose_state_unref")) state_unref(kb->compose_state);
    if (kb->compose_table && sym(kb, &table_unref, "xkb_compose_table_unref")) table_unref(kb->compose_table);
    kb->compose_state = NULL;
    kb->compose_table = NULL;
    kb->compose_tried = false;
}

bool tr_panel_keyboard_set_keymap(tr_panel_keyboard_t *kb, const char *data, size_t len) {
    if (!kb->started) {
        tr_xkb_init(&kb->xkb);
        kb->started = true;
    }
    return tr_xkb_load_keymap(&kb->xkb, data, len, NULL) >= 0;
}

void tr_panel_keyboard_set_mods(tr_panel_keyboard_t *kb, uint32_t depressed, uint32_t latched,
                                uint32_t locked, uint32_t group) {
    kb->mods = depressed;
    if (kb->xkb.state) {
        (void)kb->xkb.api.state_update_mask(kb->xkb.state, depressed, latched, locked, 0, 0, group);
    }
}

static void load_compose(tr_panel_keyboard_t *kb) {
    if (kb->compose_tried) return;
    kb->compose_tried = true;
    void *(*table_new)(struct xkb_context *, const char *, int);
    void *(*state_new)(void *, int);
    if (!sym(kb, &table_new, "xkb_compose_table_new_from_locale") ||
        !sym(kb, &state_new, "xkb_compose_state_new")) {
        return;
    }
    const char *locale = getenv("LC_ALL");
    if (!locale || !locale[0]) locale = getenv("LC_CTYPE");
    if (!locale || !locale[0]) locale = getenv("LANG");
    if (!locale || !locale[0]) locale = "C";
    kb->compose_table = table_new(kb->xkb.ctx, locale, 0);
    if (kb->compose_table) kb->compose_state = state_new(kb->compose_table, 0);
}

void tr_panel_keyboard_reset_compose(tr_panel_keyboard_t *kb) {
    void (*reset)(void *);
    if (kb->compose_state && sym(kb, &reset, "xkb_compose_state_reset")) reset(kb->compose_state);
}

void tr_panel_keyboard_destroy(tr_panel_keyboard_t *kb) {
    if (!kb->started) return;
    if (kb->xkb.api.dl_handle) free_compose(kb);
    tr_xkb_destroy(&kb->xkb);
    memset(kb, 0, sizeof(*kb));
}

/* Returns true if the compose sequence used up this key. */
static bool feed_compose(tr_panel_keyboard_t *kb, uint32_t keycode, tr_key_input_t *in) {
    uint32_t (*get_sym)(struct xkb_state *, uint32_t);
    int (*feed)(void *, uint32_t), (*status)(void *), (*get_utf8)(void *, char *, size_t);
    load_compose(kb);
    if (!kb->compose_state || !sym(kb, &get_sym, "xkb_state_key_get_one_sym") ||
        !sym(kb, &feed, "xkb_compose_state_feed") ||
        !sym(kb, &status, "xkb_compose_state_get_status") ||
        !sym(kb, &get_utf8, "xkb_compose_state_get_utf8")) {
        return false;
    }
    (void)feed(kb->compose_state, get_sym(kb->xkb.state, keycode));
    switch (status(kb->compose_state)) {
    case COMPOSE_COMPOSING:
        return true;
    case COMPOSE_COMPOSED:
        if (get_utf8(kb->compose_state, in->text, sizeof(in->text)) > 0) in->act = TR_KEY_ACT_TEXT;
        tr_panel_keyboard_reset_compose(kb);
        return true;
    case COMPOSE_CANCELLED:
        tr_panel_keyboard_reset_compose(kb);
        return true;
    default:
        return false;
    }
}

static void encode_utf8(uint32_t cp, char out[5]) {
    size_t n = 0;
    if (cp < 0x80) {
        out[n++] = (char)cp;
    } else if (cp < 0x800) {
        out[n++] = (char)(0xC0 | cp >> 6);
        out[n++] = (char)(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        out[n++] = (char)(0xE0 | cp >> 12);
        out[n++] = (char)(0x80 | (cp >> 6 & 0x3F));
        out[n++] = (char)(0x80 | (cp & 0x3F));
    } else {
        out[n++] = (char)(0xF0 | cp >> 18);
        out[n++] = (char)(0x80 | (cp >> 12 & 0x3F));
        out[n++] = (char)(0x80 | (cp >> 6 & 0x3F));
        out[n++] = (char)(0x80 | (cp & 0x3F));
    }
    out[n] = '\0';
}

static char us_layout_char(uint32_t key, bool shift) {
    static const char k_plain[] = "\0\0" "1234567890-=\0\0qwertyuiop[]\0\0asdfghjkl;'`\0\\zxcvbnm,./";
    static const char k_shift[] = "\0\0" "!@#$%^&*()_+\0\0QWERTYUIOP{}\0\0ASDFGHJKL:\"~\0|ZXCVBNM<>?";
    if (key == 57) return ' ';
    if (key >= sizeof(k_plain) - 1) return '\0';
    return shift ? k_shift[key] : k_plain[key];
}

tr_key_input_t tr_panel_keyboard_press(tr_panel_keyboard_t *kb, uint32_t key) {
    tr_key_input_t in = { TR_KEY_ACT_NONE, "" };
    switch (key) {
    case KEY_CODE_LEFT:   in.act = TR_KEY_ACT_LEFT; return in;
    case KEY_CODE_RIGHT:  in.act = TR_KEY_ACT_RIGHT; return in;
    case KEY_CODE_HOME:   in.act = TR_KEY_ACT_HOME; return in;
    case KEY_CODE_END:    in.act = TR_KEY_ACT_END; return in;
    case KEY_CODE_DELETE: in.act = TR_KEY_ACT_DELETE; return in;
    default: break;
    }

    if (kb->xkb.state && kb->xkb.api.state_key_get_utf32) {
        const tr_xkb_api_t *api = &kb->xkb.api;
        uint32_t held = api->state_serialize_mods(kb->xkb.state,
                                                  TR_XKB_STATE_MODS_DEPRESSED | TR_XKB_STATE_MODS_LATCHED);
        bool shortcut = (held & (kb->xkb.ctrl_mask | kb->xkb.mod1_mask | kb->xkb.mod4_mask)) != 0;
        if (!shortcut && feed_compose(kb, key + 8u, &in)) return in;
        /* The keymap decides which key is Backspace, Return or Escape (e.g. caps:escape). */
        uint32_t cp = api->state_key_get_utf32(kb->xkb.state, key + 8u);
        switch (cp) {
        case 0:            break;
        case 1:            in.act = TR_KEY_ACT_SELECT_ALL; break; /* Ctrl+A */
        case 8:            in.act = TR_KEY_ACT_BACKSPACE; break;
        case '\r':
        case '\n':         in.act = TR_KEY_ACT_ENTER; break;
        case 27:           in.act = TR_KEY_ACT_ESCAPE; break;
        case 127:          in.act = TR_KEY_ACT_DELETE; break;
        default:
            if (cp >= 0x20 && !shortcut) {
                in.act = TR_KEY_ACT_TEXT;
                encode_utf8(cp, in.text);
            }
            break;
        }
        return in;
    }

    if (key == KEY_CODE_ESC) in.act = TR_KEY_ACT_ESCAPE;
    else if (key == KEY_CODE_BACKSPACE) in.act = TR_KEY_ACT_BACKSPACE;
    else if (key == KEY_CODE_ENTER || key == KEY_CODE_KPENTER) in.act = TR_KEY_ACT_ENTER;
    else if (key == KEY_CODE_A && (kb->mods & MOD_CTRL)) in.act = TR_KEY_ACT_SELECT_ALL;
    else if (!(kb->mods & (MOD_CTRL | MOD_ALT | MOD_SUPER))) {
        in.text[0] = us_layout_char(key, (kb->mods & MOD_SHIFT) != 0);
        if (in.text[0]) in.act = TR_KEY_ACT_TEXT;
    }
    return in;
}
