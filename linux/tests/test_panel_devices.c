/* Device names and icons: text editing, keyboard input, storage, images, layout and hit testing. */
#include "tr_panel_icons.h"
#include "tr_panel_image.h"
#include "tr_panel_internal.h"

#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define CHECK(cond)                                                             \
    do {                                                                        \
        if (!(cond)) {                                                          \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);     \
            exit(1);                                                            \
        }                                                                       \
    } while (0)

static void test_text_edit(void) {
    tr_text_edit_t e;
    tr_text_edit_set(&e, "Büro", true);
    CHECK(e.select_all && e.len == 5 && tr_utf8_count(e.text) == 4);
    CHECK(tr_text_edit_insert(&e, "日本") && strcmp(e.text, "日本") == 0); /* replaces the selection */
    CHECK(tr_text_edit_backspace(&e) && strcmp(e.text, "日") == 0);
    tr_text_edit_home(&e);
    CHECK(!tr_text_edit_backspace(&e));
    CHECK(tr_text_edit_insert(&e, "ä😀") && strcmp(e.text, "ä😀日") == 0);
    tr_text_edit_move(&e, -1);
    CHECK(e.caret == 2);
    CHECK(tr_text_edit_delete(&e) && strcmp(e.text, "ä日") == 0);
    tr_text_edit_end(&e);
    CHECK(!tr_text_edit_delete(&e));
    tr_text_edit_select_all(&e);
    CHECK(tr_text_edit_delete(&e) && e.len == 0 && e.caret == 0);
    CHECK(!tr_text_edit_backspace(&e));

    /* Control characters, broken and overlong UTF-8, surrogates */
    tr_text_edit_set(&e, "a\n\x01" "b\xff\xc3" "c\xc0\xaf\xed\xa0\x80" "d", false);
    CHECK(strcmp(e.text, "abcd") == 0);
    CHECK(!tr_text_edit_insert(&e, "\t"));

    /* 64 characters, not bytes */
    tr_text_edit_set(&e, "", false);
    for (int i = 0; i < 100; ++i) (void)tr_text_edit_insert(&e, "😀");
    CHECK(tr_utf8_count(e.text) == TR_TEXT_EDIT_MAX_CHARS && e.len == 256);
    CHECK(!tr_text_edit_insert(&e, "x"));

    char out[TR_TEXT_EDIT_CAP];
    tr_text_edit_set(&e, "  My PC ", false);
    CHECK(tr_text_edit_trimmed(&e, out, sizeof(out)) == 5 && strcmp(out, "My PC") == 0);
    tr_text_edit_set(&e, "   ", false);
    CHECK(tr_text_edit_trimmed(&e, out, sizeof(out)) == 0 && !out[0]);
}

static void expect_key(tr_panel_keyboard_t *kb, uint32_t key, tr_key_act_t act, const char *text) {
    tr_key_input_t in = tr_panel_keyboard_press(kb, key);
    if (in.act != act || strcmp(in.text, text) != 0) {
        fprintf(stderr, "key %u: act=%d text='%s', expected act=%d text='%s'\n", key, in.act, in.text, act, text);
        exit(1);
    }
}

static void test_keyboard_fallback(void) {
    tr_panel_keyboard_t kb;
    memset(&kb, 0, sizeof(kb));
    expect_key(&kb, 16, TR_KEY_ACT_TEXT, "q");
    expect_key(&kb, 53, TR_KEY_ACT_TEXT, "/");
    expect_key(&kb, 43, TR_KEY_ACT_TEXT, "\\");
    expect_key(&kb, 11, TR_KEY_ACT_TEXT, "0");
    expect_key(&kb, 57, TR_KEY_ACT_TEXT, " ");
    expect_key(&kb, 42, TR_KEY_ACT_NONE, "");
    expect_key(&kb, 14, TR_KEY_ACT_BACKSPACE, "");
    expect_key(&kb, 28, TR_KEY_ACT_ENTER, "");
    expect_key(&kb, 1, TR_KEY_ACT_ESCAPE, "");
    expect_key(&kb, 105, TR_KEY_ACT_LEFT, "");
    tr_panel_keyboard_set_mods(&kb, 1, 0, 0, 0);
    expect_key(&kb, 30, TR_KEY_ACT_TEXT, "A");
    expect_key(&kb, 3, TR_KEY_ACT_TEXT, "@");
    tr_panel_keyboard_set_mods(&kb, 4, 0, 0, 0);
    expect_key(&kb, 30, TR_KEY_ACT_SELECT_ALL, "");
    expect_key(&kb, 46, TR_KEY_ACT_NONE, "");
    tr_panel_keyboard_destroy(&kb);
}

/* German layout with a remapped Caps Lock, when libxkbcommon and its data are installed. */
static void test_keyboard_layout(void) {
    struct { const char *rules, *model, *layout, *variant, *options; } names = {
        "evdev", "pc105", "de", "", "caps:escape" };
    void *h = dlopen("libxkbcommon.so.0", RTLD_LAZY | RTLD_LOCAL);
    void *(*ctx_new)(int) = NULL, *(*from_names)(void *, const void *, int) = NULL;
    char *(*as_string)(void *, int) = NULL;
    void (*ctx_unref)(void *) = NULL, (*map_unref)(void *) = NULL;
    if (h) {
        *(void **)&ctx_new = dlsym(h, "xkb_context_new");
        *(void **)&ctx_unref = dlsym(h, "xkb_context_unref");
        *(void **)&from_names = dlsym(h, "xkb_keymap_new_from_names");
        *(void **)&as_string = dlsym(h, "xkb_keymap_get_as_string");
        *(void **)&map_unref = dlsym(h, "xkb_keymap_unref");
    }
    void *ctx = ctx_new ? ctx_new(0) : NULL;
    void *map = ctx ? from_names(ctx, &names, 0) : NULL;
    char *text = map ? as_string(map, 1) : NULL;
    if (!text) {
        puts("test_panel_devices: no xkb keymaps installed, layout test skipped");
    } else {
        setenv("LC_ALL", "en_US.UTF-8", 1);
        tr_panel_keyboard_t kb;
        memset(&kb, 0, sizeof(kb));
        CHECK(!tr_panel_keyboard_set_keymap(&kb, "broken", 6));
        expect_key(&kb, 21, TR_KEY_ACT_TEXT, "y"); /* still usable without a keymap */
        CHECK(tr_panel_keyboard_set_keymap(&kb, text, strlen(text) + 1));
        expect_key(&kb, 21, TR_KEY_ACT_TEXT, "z");
        expect_key(&kb, 39, TR_KEY_ACT_TEXT, "ö");
        expect_key(&kb, 14, TR_KEY_ACT_BACKSPACE, "");
        expect_key(&kb, 96, TR_KEY_ACT_ENTER, "");
        expect_key(&kb, 58, TR_KEY_ACT_ESCAPE, "");
        tr_panel_keyboard_set_mods(&kb, kb.xkb.shift_mask, 0, 0, 0);
        expect_key(&kb, 39, TR_KEY_ACT_TEXT, "Ö");
        tr_panel_keyboard_set_mods(&kb, 1u << 7, 0, 0, 0); /* AltGr */
        expect_key(&kb, 18, TR_KEY_ACT_TEXT, "€");
        tr_panel_keyboard_set_mods(&kb, kb.xkb.ctrl_mask, 0, 0, 0);
        expect_key(&kb, 30, TR_KEY_ACT_SELECT_ALL, "");
        expect_key(&kb, 46, TR_KEY_ACT_NONE, "");
        tr_panel_keyboard_set_mods(&kb, 0, 0, 0, 0);
        expect_key(&kb, 13, TR_KEY_ACT_NONE, ""); /* dead acute */
        if (kb.compose_state) {
            expect_key(&kb, 18, TR_KEY_ACT_TEXT, "é");
            expect_key(&kb, 18, TR_KEY_ACT_TEXT, "e");
        }
        tr_panel_keyboard_destroy(&kb);
    }
    free(text);
    if (map) map_unref(map);
    if (ctx) ctx_unref(ctx);
    if (h) dlclose(h);
}

static bool exists(const char *path) {
    return access(path, F_OK) == 0;
}

static void test_storage(const char *dir) {
    char settings[256], path[512], img_path[512];
    snprintf(settings, sizeof(settings), "%s/cfg/settings.json", dir);
    setenv("TAILREMOTE_SETTINGS_PATH", settings, 1);
    CHECK(tr_device_customs_path(path, sizeof(path)) && strstr(path, "/cfg/devices.json"));

    tr_device_customs_t a = { 0 }, b = { 0 };
    CHECK(tr_device_customs_load(&a) && a.count == 0);
    CHECK(tr_device_customs_put(&a, "node\"1", "Büro \\ \"PC\"", "server", NULL, NULL));
    struct stat sb;
    CHECK(stat(path, &sb) == 0 && (sb.st_mode & 0777) == 0600);

    /* A second panel adds an entry; the first one must keep it when it writes again. */
    CHECK(tr_device_customs_load(&b) && b.count == 1);
    CHECK(tr_device_customs_put(&b, "peer.ts.net", "Other", "", NULL, NULL));
    CHECK(tr_device_customs_put(&a, "node\"1", "New", "", NULL, NULL));
    CHECK(a.count == 2);
    const tr_device_custom_t *c = tr_device_customs_find(&a, "unknown", "peer.ts.net");
    CHECK(c && strcmp(c->name, "Other") == 0);
    c = tr_device_customs_find(&a, "node\"1", "peer.ts.net"); /* the id wins */
    CHECK(c && strcmp(c->name, "New") == 0 && !c->icon[0]);
    CHECK(!tr_device_customs_find(&a, "", ""));

    char name[32];
    CHECK(tr_device_image_store("data", 4, name, sizeof(name)));
    CHECK(tr_device_image_path(name, img_path, sizeof(img_path)));
    CHECK(stat(img_path, &sb) == 0 && (sb.st_mode & 0777) == 0600);
    CHECK(!tr_device_image_path("../settings.json", img_path + 0, 1));
    CHECK(tr_device_customs_put(&a, "node\"1", "New", "", name, (uint8_t *)calloc(1, 4)));
    CHECK(tr_device_customs_load(&a));
    c = tr_device_customs_find(&a, "node\"1", "");
    CHECK(c && strcmp(c->image, name) == 0 && c->pixels); /* cache survives a reload */

    /* Reset removes the entry and its image, nothing else. */
    CHECK(tr_device_customs_put(&a, "node\"1", "", "", "", NULL));
    CHECK(a.count == 1 && !exists(img_path));
    CHECK(tr_device_customs_load(&b) && b.count == 1);

    /* Unknown content is cleaned up on read. */
    const char *odd = "{\"devices\":{\"x\":{\"name\":\"a\\u0007b\",\"icon\":\"../x\",\"image\":\"../../etc/passwd\"},\"y\":3}}";
    CHECK(tr_settings_write_atomic_0600(path, odd, strlen(odd)));
    CHECK(tr_device_customs_load(&b) && b.count == 1);
    CHECK(strcmp(b.items[0].name, "ab") == 0 && !b.items[0].icon[0] && !b.items[0].image[0]);

    /* A file that cannot be read is never replaced. */
    CHECK(unlink(path) == 0 && symlink("/etc/hostname", path) == 0);
    CHECK(!tr_device_customs_load(&b) && b.count == 1);
    CHECK(!tr_device_customs_put(&b, "x", "y", "", NULL, NULL));
    CHECK(unlink(path) == 0);

    tr_device_customs_t mem = { .memory_only = true };
    CHECK(tr_device_customs_put(&mem, "x", "y", "tv", NULL, NULL) && mem.count == 1);
    CHECK(!exists(path));
    tr_device_customs_free(&mem);
    tr_device_customs_free(&a);
    tr_device_customs_free(&b);
}

static void test_images(const char *dir) {
    tr_gfx_t g;
    if (!tr_panel_gfx_load(&g)) {
        puts("test_panel_devices: cairo not installed, image test skipped");
        return;
    }
    /* 300x100 with a green centre square; the crop must drop the red sides. */
    cairo_surface_t *s = g.image_surface_create(TR_CAIRO_FORMAT_ARGB32, 300, 100);
    cairo_t *cr = g.create(s);
    g.set_source_rgba(cr, 1, 0, 0, 1);
    g.paint(cr);
    g.set_source_rgba(cr, 0, 1, 0, 1);
    g.rectangle(cr, 100, 0, 100, 100);
    g.fill(cr);
    char path[512];
    snprintf(path, sizeof(path), "%s/wide.png", dir);
    CHECK(g.surface_write_to_png(s, path) == 0);
    g.destroy(cr);
    g.surface_destroy(s);

    uint8_t *px = tr_panel_image_load(&g, path);
    CHECK(px);
    uint32_t mid, left;
    memcpy(&mid, px + (64 * 128 + 64) * 4, 4);
    memcpy(&left, px + (64 * 128 + 4) * 4, 4);
    CHECK(mid == 0xFF00FF00u && left == 0xFF00FF00u);

    char *png = NULL;
    size_t len = 0;
    CHECK(tr_panel_image_encode_png(&g, px, &png, &len) && memcmp(png, "\x89PNG", 4) == 0);
    FILE *f = fopen(path, "wb");
    CHECK(f && fwrite(png, 1, len, f) == len && fclose(f) == 0);
    uint8_t *again = tr_panel_image_load(&g, path);
    CHECK(again && memcmp(again, px, 128 * 128 * 4) == 0);
    free(again);

    /* A header that promises a huge image, and a file that is no image at all */
    memcpy(png + 16, "\x7f\xff\xff\xff\x7f\xff\xff\xff", 8);
    f = fopen(path, "wb");
    CHECK(f && fwrite(png, 1, len, f) == len && fclose(f) == 0);
    CHECK(!tr_panel_image_load(&g, path));
    f = fopen(path, "wb");
    CHECK(f && fputs("not an image", f) >= 0 && fclose(f) == 0);
    CHECK(!tr_panel_image_load(&g, path));
    CHECK(!tr_panel_image_load(&g, "/nonexistent.png"));
    free(png);
    free(px);
    CHECK(unlink(path) == 0);
    tr_panel_gfx_unload(&g);
}

static void fill_peers(tr_panel_state_t *st, size_t n) {
    st->peer_count = n;
    for (size_t i = 0; i < n; ++i) {
        tr_panel_peer_t *p = &st->peers[i];
        memset(p, 0, sizeof(*p));
        snprintf(p->id, sizeof(p->id), "id%zu", i);
        snprintf(p->hostname, sizeof(p->hostname), "peer-%zu", i);
        snprintf(p->url, sizeof(p->url), "https://peer-%zu:7443", i);
        p->online = i % 3 != 2;
    }
}

static tr_hit_kind_t hit_center(const tr_layout_t *l, const tr_panel_state_t *st, tr_rect_t r) {
    return tr_panel_hit_test(l, st, 0.0, r.x + r.w * 0.5, r.y + r.h * 0.5).kind;
}

static void test_layout(void) {
    static tr_panel_state_t st;
    tr_layout_t l;
    int w = 0, h = 0;
    memset(&st, 0, sizeof(st));
    snprintf(st.url, sizeof(st.url), "https://x.ts.net:7443");
    st.ts_state = TR_TS_STATE_ON;
    st.qr_valid = true;
    fill_peers(&st, 3);

    tr_panel_preferred_size(&st, &w, &h);
    CHECK(w == 520 && h == 504);
    tr_panel_compute_layout(w, h, &st, &l);
    CHECK(l.share_card.h == 120.0);
    CHECK(l.qr_badge.y - l.share_card.y == 16.0);
    CHECK(l.share_card.x + l.share_card.w - l.qr_badge.x - l.qr_badge.w == 16.0);
    CHECK(l.copy_btn.y + l.copy_btn.h == l.qr_badge.y + l.qr_badge.h);
    CHECK(l.peers_card.h == 3 * 60 + 6 && l.footer.y - l.peers_card.y - l.peers_card.h == 16.0);
    CHECK(tr_panel_max_peers_scroll(&l, 3) == 0.0); /* no scrollbar when everything fits */
    CHECK(hit_center(&l, &st, l.copy_btn) == TR_HIT_COPY_BTN);
    CHECK(hit_center(&l, &st, l.qr_badge) == TR_HIT_QR_BADGE);

    /* Rows: 6px around the hover surface, 10px inside it */
    tr_rect_t r0 = tr_panel_peer_row_rect(&l, 0, 0.0), r1 = tr_panel_peer_row_rect(&l, 1, 0.0);
    tr_rect_t h0 = tr_panel_peer_hover_rect(&r0), h1 = tr_panel_peer_hover_rect(&r1);
    tr_rect_t btn = tr_panel_peer_action_btn_rect(&r0), more = tr_panel_peer_more_btn_rect(&r0, true);
    CHECK(h0.x - l.peers_card.x == 6.0 && h0.y - l.peers_card.y == 6.0);
    CHECK(h1.y - h0.y - h0.h == 6.0);
    CHECK(btn.y - h0.y == 10.0 && h0.x + h0.w - btn.x - btn.w == 10.0 && btn.h == 34.0);
    CHECK(btn.x == l.qr_badge.x && more.x + more.w == btn.x - 4.0);
    CHECK(hit_center(&l, &st, btn) == TR_HIT_PEER_ACTION);
    CHECK(hit_center(&l, &st, more) == TR_HIT_PEER_MORE);
    CHECK(tr_panel_hit_test(&l, &st, 0.0, h0.x + 100.0, h0.y + h0.h + 3.0).kind == TR_HIT_NONE);
    tr_rect_t r2 = tr_panel_peer_row_rect(&l, 2, 0.0); /* offline and not wakeable: no button */
    more = tr_panel_peer_more_btn_rect(&r2, false);
    CHECK(more.x + more.w == btn.x + btn.w && hit_center(&l, &st, more) == TR_HIT_PEER_MORE);

    /* Tailscale off: one action button instead of link and QR code */
    st.ts_state = TR_TS_STATE_OFF;
    tr_panel_compute_layout(w, h, &st, &l);
    CHECK(hit_center(&l, &st, l.copy_btn) == TR_HIT_TS_ACTION);
    CHECK(hit_center(&l, &st, l.qr_badge) == TR_HIT_NONE);
    st.ts_turning_on = true;
    CHECK(hit_center(&l, &st, l.copy_btn) == TR_HIT_NONE);
    st.ts_turning_on = false;
    st.ts_state = TR_TS_STATE_ON;

    /* LAN card: rows line up with the QR code */
    st.share_tab = TR_TAB_DIRECT;
    tr_panel_compute_layout(w, h, &st, &l);
    CHECK(l.share_card.h == 72.0);
    st.direct_enabled = true;
    tr_panel_compute_layout(w, h, &st, &l);
    CHECK(l.share_card.h == 176.0 && l.direct_addr.y == l.direct_qr.y);
    CHECK(l.direct_copy.y + l.direct_copy.h == l.direct_qr.y + l.direct_qr.h);
    CHECK(l.direct_rotate.w == 34.0 && l.direct_rotate.h == 34.0);
    CHECK(l.share_card.y + l.share_card.h - l.direct_qr.y - l.direct_qr.h == 16.0);
    st.direct_enabled = false;
    st.share_tab = TR_TAB_TAILSCALE;

    /* Long list: clipped above the footer and scrollable; narrow window: no QR code */
    fill_peers(&st, 20);
    tr_panel_preferred_size(&st, &w, &h);
    CHECK(h == TR_PANEL_MAX_H);
    tr_panel_compute_layout(TR_PANEL_MIN_W, h, &st, &l);
    CHECK(l.peers_card.y + l.peers_card.h == l.footer.y - 16.0);
    CHECK(tr_panel_max_peers_scroll(&l, 20) == 20 * 60 + 6 - l.peers_card.h);
    CHECK(l.qr_badge.w == 0.0);
    fill_peers(&st, 0);
    tr_panel_preferred_size(&st, &w, &h);
    CHECK(h == TR_PANEL_MIN_H);
}

static void test_menu_and_editor(void) {
    static tr_panel_state_t st;
    tr_layout_t l;
    tr_device_customs_t devices = { .memory_only = true };
    tr_menu_item_t items[TR_MENU_MAX_ITEMS];
    memset(&st, 0, sizeof(st));
    st.devices = &devices;
    fill_peers(&st, 3);
    CHECK(tr_panel_menu_items(&st.peers[0], items) == 3 && items[0] == TR_MENU_ACTION && items[2] == TR_MENU_EDIT);
    CHECK(tr_panel_menu_items(&st.peers[2], items) == 2 && items[0] == TR_MENU_COPY_LINK);
    CHECK(strcmp(tr_panel_peer_action_label(&st.peers[2]), "Wake") == 0);

    tr_panel_compute_layout(520, 504, &st, &l);
    tr_panel_open_menu_at_button(&st, &l, 0, 0.0);
    tr_panel_compute_layout(520, 504, &st, &l);
    tr_hit_t hit = tr_panel_hit_test(&l, &st, 0.0, l.menu_items[1].x + 5.0, l.menu_items[1].y + 5.0);
    CHECK(hit.kind == TR_HIT_MENU_ITEM && hit.peer_index == 1);
    CHECK(tr_panel_hit_test(&l, &st, 0.0, 5.0, 5.0).kind == TR_HIT_MENU_BACKDROP);

    /* The list is reordered meanwhile: the menu still means the same device. */
    tr_panel_peer_t first = st.peers[0];
    st.peers[0] = st.peers[1];
    st.peers[1] = first;
    CHECK(strcmp(st.menu_peer.id, "id0") == 0 && tr_panel_find_peer(&st, &st.menu_peer) == 1);
    st.peer_count = 1;
    CHECK(tr_panel_find_peer(&st, &st.menu_peer) == -1);
    st.peer_count = 3;

    /* Always inside the window */
    const double corners[][2] = { { 0, 0 }, { 519, 503 }, { 519, 0 }, { 0, 503 } };
    for (size_t i = 0; i < 4; ++i) {
        tr_panel_open_menu_at_point(&st, 0, corners[i][0], corners[i][1]);
        tr_panel_compute_layout(520, 504, &st, &l);
        CHECK(l.menu_card.x >= 8.0 && l.menu_card.y >= 8.0);
        CHECK(l.menu_card.x + l.menu_card.w <= 512.0 && l.menu_card.y + l.menu_card.h <= 496.0);
    }

    tr_panel_open_editor(&st, &st.menu_peer);
    CHECK(!st.menu_open && st.editor_open && !st.editor_can_reset && !st.editor_icon_touched);
    CHECK(st.editor_icon == TR_ICON_LAPTOP);
    tr_panel_compute_layout(520, 504, &st, &l);
    CHECK(l.editor_tile_count == TR_DEVICE_ICON_COUNT);
    st.has_image_picker = true;
    tr_panel_compute_layout(520, 504, &st, &l);
    CHECK(l.editor_tile_count == TR_EDITOR_TILES);
    /* 16px padding, 12px between the blocks */
    CHECK(l.editor_field.x - l.editor_card.x == 16.0);
    CHECK(l.editor_tiles[0].y - l.editor_field.y - l.editor_field.h == 12.0);
    CHECK(l.editor_tiles[5].x + l.editor_tiles[5].w == l.editor_field.x + l.editor_field.w);
    CHECK(l.editor_save.y - l.editor_tiles[11].y - l.editor_tiles[11].h == 12.0);
    CHECK(l.editor_save.x + l.editor_save.w == l.editor_field.x + l.editor_field.w);
    CHECK(l.editor_card.y + l.editor_card.h - l.editor_save.y - l.editor_save.h == 16.0);
    hit = tr_panel_hit_test(&l, &st, 0.0, l.editor_tiles[11].x + 5.0, l.editor_tiles[11].y + 5.0);
    CHECK(hit.kind == TR_HIT_EDITOR_ICON && hit.peer_index == TR_DEVICE_ICON_COUNT);
    CHECK(hit_center(&l, &st, l.editor_save) == TR_HIT_EDITOR_SAVE);
    CHECK(tr_panel_hit_test(&l, &st, 0.0, 5.0, 5.0).kind == TR_HIT_EDITOR_BACKDROP);

    CHECK(tr_device_customs_put(&devices, "id0", "Living room", "tv", NULL, NULL));
    tr_panel_open_editor(&st, &st.editor_peer);
    CHECK(st.editor_can_reset && st.editor_icon == TR_ICON_TV && strcmp(st.editor_name.text, "Living room") == 0);
    CHECK(strcmp(tr_panel_peer_label(&st, &st.editor_peer), "Living room") == 0);
    CHECK(strcmp(st.editor_peer.hostname, "peer-0") == 0); /* the real name never changes */
    tr_panel_close_editor(&st);
    for (int i = 0; i < TR_DEVICE_ICON_COUNT; ++i) CHECK(tr_device_icon_index(tr_device_icon_key(i)) == i);
    CHECK(tr_device_icon_index("") == -1 && !tr_device_icon_key(TR_DEVICE_ICON_COUNT));
    tr_device_customs_free(&devices);
}

int main(void) {
    char dir[] = "/tmp/tr-panel-devices-XXXXXX";
    CHECK(mkdtemp(dir));
    test_text_edit();
    test_keyboard_fallback();
    test_keyboard_layout();
    test_storage(dir);
    test_images(dir);
    test_layout();
    test_menu_and_editor();
    char cleanup[128];
    snprintf(cleanup, sizeof(cleanup), "rm -rf '%s'", dir);
    CHECK(system(cleanup) == 0);
    puts("test_panel_devices: all checks passed");
    return 0;
}
