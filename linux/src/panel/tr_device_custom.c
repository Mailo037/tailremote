#include "tr_device_custom.h"
#include "tr_json.h"
#include "tr_settings.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/random.h>
#include <sys/stat.h>
#include <unistd.h>

enum {
    MAX_FILE_BYTES = 512 * 1024,
    MAX_DEVICES = 512,
};

/* devices.json lives next to settings.json, also when TAILREMOTE_SETTINGS_PATH moves it. */
static bool sibling_path(const char *leaf, char *out, size_t cap) {
    char settings[PATH_MAX];
    if (!tr_settings_path(settings, sizeof(settings))) return false;
    const char *slash = strrchr(settings, '/');
    int dir_len = slash ? (int)(slash - settings) + 1 : 0;
    int n = snprintf(out, cap, "%.*s%s", dir_len, settings, leaf);
    return n > 0 && (size_t)n < cap;
}

bool tr_device_customs_path(char *out, size_t cap) {
    return sibling_path("devices.json", out, cap);
}

static bool is_image_name(const char *name) {
    /* 16 hex digits + ".png"; anything else could point outside the image folder. */
    if (!name || strlen(name) != 20 || strcmp(name + 16, ".png") != 0) return false;
    return strspn(name, "0123456789abcdef") >= 16;
}

static bool is_icon_key(const char *icon) {
    size_t n = strlen(icon);
    return n > 0 && n < 16 && strspn(icon, "abcdefghijklmnopqrstuvwxyz") == n;
}

bool tr_device_image_path(const char *name, char *out, size_t cap) {
    if (!is_image_name(name)) return false;
    char leaf[64];
    snprintf(leaf, sizeof(leaf), "device-icons/%s", name);
    return sibling_path(leaf, out, cap);
}

void tr_device_image_remove(const char *name) {
    char path[PATH_MAX];
    if (tr_device_image_path(name, path, sizeof(path))) (void)unlink(path);
}

bool tr_device_image_store(const char *png, size_t len, char *name_out, size_t cap) {
    if (!png || len == 0 || cap < 21) return false;
    uint8_t rnd[8];
    if (getrandom(rnd, sizeof(rnd), 0) != (ssize_t)sizeof(rnd)) return false;
    char name[21];
    for (size_t i = 0; i < sizeof(rnd); ++i) snprintf(name + i * 2, 3, "%02x", rnd[i]);
    memcpy(name + 16, ".png", 5);
    char path[PATH_MAX];
    if (!tr_device_image_path(name, path, sizeof(path)) ||
        !tr_settings_write_atomic_0600(path, png, len)) {
        return false;
    }
    memcpy(name_out, name, sizeof(name));
    return true;
}

static void free_items(tr_device_custom_t *items, size_t count) {
    for (size_t i = 0; i < count; ++i) free(items[i].pixels);
    free(items);
}

void tr_device_customs_free(tr_device_customs_t *list) {
    if (!list) return;
    free_items(list->items, list->count);
    list->items = NULL;
    list->count = 0;
}

static tr_device_custom_t *find_key(tr_device_custom_t *items, size_t count, const char *key) {
    if (!key || !key[0]) return NULL;
    for (size_t i = 0; i < count; ++i) {
        if (strcmp(items[i].key, key) == 0) return &items[i];
    }
    return NULL;
}

const tr_device_custom_t *tr_device_customs_find(const tr_device_customs_t *list,
                                                 const char *id, const char *dns) {
    if (!list) return NULL;
    const tr_device_custom_t *hit = find_key(list->items, list->count, id);
    return hit ? hit : find_key(list->items, list->count, dns);
}

/* Returns false if the file exists but cannot be read, so callers never overwrite it blindly. */
static bool read_items(tr_device_custom_t **out_items, size_t *out_count) {
    *out_items = NULL;
    *out_count = 0;
    char path[PATH_MAX];
    if (!tr_device_customs_path(path, sizeof(path))) return false;
    int fd = open(path, O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0) return errno == ENOENT;
    struct stat sb;
    if (fstat(fd, &sb) != 0 || !S_ISREG(sb.st_mode) || sb.st_uid != geteuid() ||
        sb.st_size > MAX_FILE_BYTES) {
        close(fd);
        return false;
    }
    char *buf = (char *)malloc((size_t)sb.st_size + 1);
    if (!buf) {
        close(fd);
        return false;
    }
    size_t n = 0;
    while (n < (size_t)sb.st_size) {
        ssize_t r = read(fd, buf + n, (size_t)sb.st_size - n);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) break;
        n += (size_t)r;
    }
    close(fd);
    buf[n] = '\0';
    tr_jv_t *root = n ? tr_json_parse(buf, n) : NULL;
    free(buf);

    const tr_jv_t *devices = tr_jv_is_obj(root) ? tr_jv_get(root, "devices") : NULL;
    size_t total = tr_jv_is_obj(devices) ? devices->u.obj.count : 0;
    if (total > MAX_DEVICES) total = MAX_DEVICES;
    tr_device_custom_t *items = total ? (tr_device_custom_t *)calloc(total, sizeof(*items)) : NULL;
    if (total && !items) {
        tr_json_free(root);
        return false;
    }
    size_t count = 0;
    for (size_t i = 0; i < total; ++i) {
        const char *key = devices->u.obj.pairs[i].key;
        const tr_jv_t *v = devices->u.obj.pairs[i].val;
        if (!key || !key[0] || strlen(key) >= sizeof(items[0].key) || !tr_jv_is_obj(v) ||
            find_key(items, count, key)) {
            continue;
        }
        tr_device_custom_t *it = &items[count++];
        snprintf(it->key, sizeof(it->key), "%s", key);
        tr_text_edit_t clean;
        tr_text_edit_set(&clean, tr_jv_str(tr_jv_get(v, "name"), ""), false);
        (void)tr_text_edit_trimmed(&clean, it->name, sizeof(it->name));
        const char *icon = tr_jv_str(tr_jv_get(v, "icon"), "");
        if (is_icon_key(icon)) snprintf(it->icon, sizeof(it->icon), "%s", icon);
        const char *image = tr_jv_str(tr_jv_get(v, "image"), "");
        if (is_image_name(image)) snprintf(it->image, sizeof(it->image), "%s", image);
    }
    tr_json_free(root);
    *out_items = items;
    *out_count = count;
    return true;
}

static void adopt_items(tr_device_customs_t *list, tr_device_custom_t *items, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        tr_device_custom_t *old = find_key(list->items, list->count, items[i].key);
        if (old && !items[i].pixels && items[i].image[0] && strcmp(old->image, items[i].image) == 0) {
            items[i].pixels = old->pixels;
            old->pixels = NULL;
        }
    }
    free_items(list->items, list->count);
    list->items = items;
    list->count = count;
}

bool tr_device_customs_load(tr_device_customs_t *list) {
    if (!list || list->memory_only) return list != NULL;
    tr_device_custom_t *items = NULL;
    size_t count = 0;
    if (!read_items(&items, &count)) return false;
    adopt_items(list, items, count);
    return true;
}

static bool write_items(const char *path, const tr_device_custom_t *items, size_t count) {
    tr_jb_t jb;
    tr_jb_init(&jb, 512);
    tr_jb_obj_begin(&jb);
    tr_jb_kv_int(&jb, "version", 1);
    tr_jb_kv_obj_begin(&jb, "devices");
    for (size_t i = 0; i < count; ++i) {
        tr_jb_kv_obj_begin(&jb, items[i].key);
        if (items[i].name[0]) tr_jb_kv_str(&jb, "name", items[i].name);
        if (items[i].icon[0]) tr_jb_kv_str(&jb, "icon", items[i].icon);
        if (items[i].image[0]) tr_jb_kv_str(&jb, "image", items[i].image);
        tr_jb_obj_end(&jb);
    }
    tr_jb_obj_end(&jb);
    tr_jb_obj_end(&jb);
    size_t len = 0;
    char *json = tr_jb_take(&jb, &len);
    bool ok = json && tr_settings_write_atomic_0600(path, json, len);
    free(json);
    return ok;
}

/* Replace, add or remove one entry. On success `*items` may be reallocated. */
static bool apply_entry(tr_device_custom_t **items, size_t *count, const tr_device_custom_t *entry) {
    tr_device_custom_t *cur = find_key(*items, *count, entry->key);
    bool empty = !entry->name[0] && !entry->icon[0] && !entry->image[0] && !entry->pixels;
    if (empty) {
        if (cur) {
            free(cur->pixels);
            size_t idx = (size_t)(cur - *items);
            memmove(cur, cur + 1, (*count - idx - 1) * sizeof(**items));
            --*count;
        }
        return true;
    }
    if (!cur) {
        if (*count >= MAX_DEVICES) return false;
        tr_device_custom_t *grown =
            (tr_device_custom_t *)realloc(*items, (*count + 1) * sizeof(**items));
        if (!grown) return false;
        *items = grown;
        cur = &grown[(*count)++];
    } else {
        free(cur->pixels);
    }
    *cur = *entry;
    return true;
}

bool tr_device_customs_put(tr_device_customs_t *list, const char *key, const char *name,
                           const char *icon, const char *image, uint8_t *pixels) {
    tr_device_custom_t entry;
    memset(&entry, 0, sizeof(entry));
    if (!list || !key || !key[0] || strlen(key) >= sizeof(entry.key)) {
        free(pixels);
        return false;
    }
    snprintf(entry.key, sizeof(entry.key), "%s", key);
    snprintf(entry.name, sizeof(entry.name), "%s", name ? name : "");
    if (icon && is_icon_key(icon)) snprintf(entry.icon, sizeof(entry.icon), "%s", icon);
    if (is_image_name(image)) snprintf(entry.image, sizeof(entry.image), "%s", image);
    entry.pixels = pixels;

    if (list->memory_only) {
        bool ok = apply_entry(&list->items, &list->count, &entry);
        if (!ok) free(pixels);
        return ok;
    }

    char path[PATH_MAX];
    int lock_fd = tr_device_customs_path(path, sizeof(path)) ? tr_settings_lock_acquire(path) : -1;
    if (lock_fd < 0) {
        free(pixels);
        return false;
    }
    tr_device_custom_t *items = NULL;
    size_t count = 0;
    char old_image[sizeof(entry.image)] = { 0 };
    bool ok = read_items(&items, &count);
    if (ok) {
        const tr_device_custom_t *cur = find_key(items, count, key);
        if (cur) snprintf(old_image, sizeof(old_image), "%s", cur->image);
        ok = apply_entry(&items, &count, &entry);
        if (ok) {
            pixels = NULL; /* now owned by items */
            ok = write_items(path, items, count);
        }
    }
    tr_settings_lock_release(lock_fd);
    if (!ok) {
        free(pixels);
        free_items(items, count);
        return false;
    }
    if (old_image[0] && strcmp(old_image, entry.image) != 0) tr_device_image_remove(old_image);
    adopt_items(list, items, count);
    return true;
}
