#include "tr_text_edit.h"

#include <string.h>

size_t tr_utf8_decode(const char *s, uint32_t *out_cp) {
    const unsigned char *p = (const unsigned char *)s;
    if (!p || !p[0]) return 0;
    if (p[0] < 0x80) {
        if (out_cp) *out_cp = p[0];
        return 1;
    }
    size_t n;
    uint32_t cp, min;
    if ((p[0] & 0xE0) == 0xC0) {
        n = 2; cp = p[0] & 0x1Fu; min = 0x80;
    } else if ((p[0] & 0xF0) == 0xE0) {
        n = 3; cp = p[0] & 0x0Fu; min = 0x800;
    } else if ((p[0] & 0xF8) == 0xF0) {
        n = 4; cp = p[0] & 0x07u; min = 0x10000;
    } else {
        return 0;
    }
    for (size_t i = 1; i < n; ++i) {
        if ((p[i] & 0xC0) != 0x80) return 0; /* also stops at an early NUL */
        cp = (cp << 6) | (p[i] & 0x3Fu);
    }
    if (cp < min || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) return 0;
    if (out_cp) *out_cp = cp;
    return n;
}

size_t tr_utf8_count(const char *s) {
    size_t count = 0;
    while (s && *s) {
        size_t n = tr_utf8_decode(s, NULL);
        s += n ? n : 1;
        if (n) ++count;
    }
    return count;
}

static bool is_control(uint32_t cp) {
    return cp < 0x20 || (cp >= 0x7F && cp < 0xA0) || cp == 0x2028 || cp == 0x2029;
}

static bool clear_selection_text(tr_text_edit_t *e) {
    if (!e->select_all) return false;
    e->select_all = false;
    if (e->len == 0) return false;
    e->text[0] = '\0';
    e->len = 0;
    e->caret = 0;
    return true;
}

static size_t prev_boundary(const tr_text_edit_t *e, size_t at) {
    if (at == 0) return 0;
    --at;
    while (at > 0 && ((unsigned char)e->text[at] & 0xC0) == 0x80) --at;
    return at;
}

static size_t next_boundary(const tr_text_edit_t *e, size_t at) {
    if (at >= e->len) return e->len;
    size_t n = tr_utf8_decode(e->text + at, NULL);
    return at + (n ? n : 1);
}

static void remove_range(tr_text_edit_t *e, size_t from, size_t to) {
    memmove(e->text + from, e->text + to, e->len - to + 1);
    e->len -= to - from;
    e->caret = from;
}

bool tr_text_edit_insert(tr_text_edit_t *e, const char *utf8) {
    if (!e || !utf8) return false;
    bool changed = false;
    size_t chars = e->select_all ? 0 : tr_utf8_count(e->text);
    while (*utf8) {
        uint32_t cp = 0;
        size_t n = tr_utf8_decode(utf8, &cp);
        if (n == 0) {
            ++utf8;
            continue;
        }
        if (!is_control(cp)) {
            if (clear_selection_text(e)) changed = true;
            if (chars >= TR_TEXT_EDIT_MAX_CHARS || e->len + n >= sizeof(e->text)) break;
            memmove(e->text + e->caret + n, e->text + e->caret, e->len - e->caret + 1);
            memcpy(e->text + e->caret, utf8, n);
            e->len += n;
            e->caret += n;
            ++chars;
            changed = true;
        }
        utf8 += n;
    }
    return changed;
}

void tr_text_edit_set(tr_text_edit_t *e, const char *text, bool select_all) {
    if (!e) return;
    memset(e, 0, sizeof(*e));
    (void)tr_text_edit_insert(e, text);
    e->select_all = select_all && e->len > 0;
}

bool tr_text_edit_backspace(tr_text_edit_t *e) {
    if (clear_selection_text(e)) return true;
    if (e->caret == 0) return false;
    remove_range(e, prev_boundary(e, e->caret), e->caret);
    return true;
}

bool tr_text_edit_delete(tr_text_edit_t *e) {
    if (clear_selection_text(e)) return true;
    if (e->caret >= e->len) return false;
    remove_range(e, e->caret, next_boundary(e, e->caret));
    return true;
}

void tr_text_edit_move(tr_text_edit_t *e, int dir) {
    if (e->select_all) {
        e->select_all = false;
        e->caret = dir < 0 ? 0 : e->len;
        return;
    }
    e->caret = dir < 0 ? prev_boundary(e, e->caret) : next_boundary(e, e->caret);
}

void tr_text_edit_home(tr_text_edit_t *e) {
    e->select_all = false;
    e->caret = 0;
}

void tr_text_edit_end(tr_text_edit_t *e) {
    e->select_all = false;
    e->caret = e->len;
}

void tr_text_edit_select_all(tr_text_edit_t *e) {
    e->caret = e->len;
    e->select_all = e->len > 0;
}

size_t tr_text_edit_trimmed(const tr_text_edit_t *e, char *out, size_t cap) {
    if (!out || cap == 0) return 0;
    size_t from = 0, to = e->len;
    while (from < to && e->text[from] == ' ') ++from;
    while (to > from && e->text[to - 1] == ' ') --to;
    size_t n = to - from;
    if (n >= cap) n = cap - 1;
    memcpy(out, e->text + from, n);
    out[n] = '\0';
    return n;
}
