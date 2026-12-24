#pragma once

#include "input/tr_input_xkb.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * Turns key presses into text with the user's own layout through libxkbcommon, including dead
 * keys and compose sequences. Without the library a US layout is assumed.
 */
typedef enum {
    TR_KEY_ACT_NONE = 0,
    TR_KEY_ACT_TEXT,
    TR_KEY_ACT_BACKSPACE,
    TR_KEY_ACT_DELETE,
    TR_KEY_ACT_LEFT,
    TR_KEY_ACT_RIGHT,
    TR_KEY_ACT_HOME,
    TR_KEY_ACT_END,
    TR_KEY_ACT_ENTER,
    TR_KEY_ACT_ESCAPE,
    TR_KEY_ACT_SELECT_ALL,
} tr_key_act_t;

typedef struct {
    tr_key_act_t act;
    char text[64]; /* UTF-8 for TR_KEY_ACT_TEXT */
} tr_key_input_t;

typedef struct {
    tr_xkb_t xkb;
    bool started;
    bool compose_tried;
    void *compose_table;
    void *compose_state;
    uint32_t mods; /* raw depressed modifiers, used without xkb */
} tr_panel_keyboard_t;

/* Takes a wl_keyboard keymap (text v1) that is already in memory. */
bool tr_panel_keyboard_set_keymap(tr_panel_keyboard_t *kb, const char *data, size_t len);
void tr_panel_keyboard_set_mods(tr_panel_keyboard_t *kb, uint32_t depressed, uint32_t latched,
                                uint32_t locked, uint32_t group);
/* Forget a half-typed compose sequence. */
void tr_panel_keyboard_reset_compose(tr_panel_keyboard_t *kb);
void tr_panel_keyboard_destroy(tr_panel_keyboard_t *kb);
tr_key_input_t tr_panel_keyboard_press(tr_panel_keyboard_t *kb, uint32_t evdev_key);
