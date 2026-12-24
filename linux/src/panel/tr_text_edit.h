#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Single-line UTF-8 text field state (no drawing, no toolkit). */
enum {
    TR_TEXT_EDIT_MAX_CHARS = 64,
    TR_TEXT_EDIT_CAP = TR_TEXT_EDIT_MAX_CHARS * 4 + 1,
};

typedef struct {
    char text[TR_TEXT_EDIT_CAP]; /* always valid, NUL-terminated UTF-8 */
    size_t len;                  /* bytes */
    size_t caret;                /* byte offset on a codepoint boundary */
    bool select_all;             /* the whole text is selected; typing replaces it */
} tr_text_edit_t;

/* Decode the next codepoint. Returns its byte length, or 0 at the end or on an invalid sequence. */
size_t tr_utf8_decode(const char *s, uint32_t *out_cp);
size_t tr_utf8_count(const char *s);

/* Replace the text. Invalid bytes and control characters are dropped, the length is limited. */
void tr_text_edit_set(tr_text_edit_t *e, const char *text, bool select_all);
/* Insert UTF-8 at the caret. Returns true if anything changed. */
bool tr_text_edit_insert(tr_text_edit_t *e, const char *utf8);
bool tr_text_edit_backspace(tr_text_edit_t *e);
bool tr_text_edit_delete(tr_text_edit_t *e);
/* dir < 0 moves one codepoint left, dir > 0 right. */
void tr_text_edit_move(tr_text_edit_t *e, int dir);
void tr_text_edit_home(tr_text_edit_t *e);
void tr_text_edit_end(tr_text_edit_t *e);
void tr_text_edit_select_all(tr_text_edit_t *e);
/* Copy the text without leading and trailing blanks. Returns its byte length. */
size_t tr_text_edit_trimmed(const tr_text_edit_t *e, char *out, size_t cap);
