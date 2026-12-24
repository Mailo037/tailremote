#pragma once

#include "tr_text_edit.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * Per-device display name and icon chosen by this user, stored only on this computer in
 * <config dir>/devices.json (images in <config dir>/device-icons). Display only: never used for
 * host identity, Wake-on-LAN or window matching.
 *
 * This is a separate file because every writer of settings.json rebuilds that file from the
 * fields it knows, which would drop these entries.
 */
enum { TR_DEVICE_IMAGE_SIZE = 128 };

typedef struct {
    char key[256];               /* stable peer id, or DNS name if there is no id */
    char name[TR_TEXT_EDIT_CAP]; /* empty = original name */
    char icon[16];               /* empty = automatic icon */
    char image[32];              /* file name inside device-icons, empty = no image */
    uint8_t *pixels;             /* cached premultiplied ARGB32, TR_DEVICE_IMAGE_SIZE square */
} tr_device_custom_t;

typedef struct {
    tr_device_custom_t *items;
    size_t count;
    bool memory_only; /* previews and fuzzing never touch the user's files */
} tr_device_customs_t;

bool tr_device_customs_path(char *out, size_t cap);
/* Load the file; a missing file is an empty list. Cached pixels of unchanged images are kept. */
bool tr_device_customs_load(tr_device_customs_t *list);
void tr_device_customs_free(tr_device_customs_t *list);
const tr_device_custom_t *tr_device_customs_find(const tr_device_customs_t *list,
                                                 const char *id, const char *dns);
/*
 * Store one entry (all fields empty removes it) while keeping entries other panels wrote.
 * Takes ownership of `pixels` in every case.
 */
bool tr_device_customs_put(tr_device_customs_t *list, const char *key, const char *name,
                           const char *icon, const char *image, uint8_t *pixels);

/* Write PNG bytes to a new private file and return its name. */
bool tr_device_image_store(const char *png, size_t len, char *name_out, size_t cap);
bool tr_device_image_path(const char *name, char *out, size_t cap);
void tr_device_image_remove(const char *name);
