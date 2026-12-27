#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

// Callers serialize all operations with the host's session lock (MainActor on
// macOS). Only the default mode and the blocked devices are persisted. Never expose the viewer key in
// status, management commands, or URLs.
#define TR_VIEWER_HEADER "X-TailRemote-Viewer"
#define TR_ACCESS_CAPACITY 32
#define TR_BLOCKED_CAPACITY 64
#define TR_ACCESS_WAIT_MS 90000
#define TR_ACCESS_GRACE_MS 30000

typedef enum {
    TR_CONTROL, TR_VIEW, TR_ASK, TR_DENIED, TR_INVALID
} tr_access_role;

typedef struct {
    uint64_t id;
    char address[64], key[33];
    bool direct;
    tr_access_role role;
    uint64_t expires;
} tr_viewer;

// A Tailscale device has an IPv4 and an IPv6 address; alias holds the second one
// so that switching the address family does not get around a block.
typedef struct {
    char address[64], alias[64];
} tr_blocked;

typedef struct {
    tr_access_role mode;
    uint64_t serial;
    tr_viewer entries[TR_ACCESS_CAPACITY];
    tr_viewer refused; // answer for blocked devices, never takes up an entry
    tr_blocked blocked[TR_BLOCKED_CAPACITY];
} tr_access;

static inline const char *tr_role_name(tr_access_role role) {
    switch (role) {
    case TR_CONTROL: return "control";
    case TR_VIEW: return "view";
    case TR_ASK: return "ask";
    case TR_DENIED: return "denied";
    default: return "invalid";
    }
}

static inline tr_access_role tr_parse_role(const char *name) {
    if (!name) return TR_INVALID;
    if (!strcmp(name, "control")) return TR_CONTROL;
    if (!strcmp(name, "view")) return TR_VIEW;
    if (!strcmp(name, "ask")) return TR_ASK;
    if (!strcmp(name, "denied")) return TR_DENIED;
    return TR_INVALID;
}

static inline bool tr_admitted(tr_access_role role) {
    return role == TR_CONTROL || role == TR_VIEW;
}

static inline tr_viewer *tr_viewer_by_id(tr_access *access, uint64_t id) {
    if (!id) return NULL;
    for (int i = 0; i < TR_ACCESS_CAPACITY; i++)
        if (access->entries[i].id == id) return &access->entries[i];
    return NULL;
}

// Mark live transports before expiring inactive grants. The short grace
// period lets the same page renegotiate codecs or recover a dropped stream.
static inline void tr_access_live(tr_access *access, uint64_t id, uint64_t now) {
    tr_viewer *v = tr_viewer_by_id(access, id);
    if (v && tr_admitted(v->role)) v->expires = now + TR_ACCESS_GRACE_MS;
}

static inline void tr_access_expire(tr_access *access, uint64_t now) {
    for (int i = 0; i < TR_ACCESS_CAPACITY; i++) {
        tr_viewer *v = &access->entries[i];
        if (v->id && v->expires <= now) memset(v, 0, sizeof(*v));
    }
}

static inline void tr_access_revoke_direct(tr_access *access) {
    for (int i = 0; i < TR_ACCESS_CAPACITY; i++) {
        tr_viewer *v = &access->entries[i];
        if (v->direct) memset(v, 0, sizeof(*v));
    }
}

static inline tr_viewer *tr_access_find(tr_access *access, const char *address,
                                        bool direct, const char *key) {
    if (!key || !address || strlen(key) != 32) return NULL;
    for (int i = 0; i < TR_ACCESS_CAPACITY; i++) {
        tr_viewer *v = &access->entries[i];
        if (v->id && v->direct == direct && !strcmp(v->address, address) &&
            !strcmp(v->key, key)) return v;
    }
    return NULL;
}

static inline tr_blocked *tr_access_blocked(tr_access *access, const char *address) {
    if (!address || !*address) return NULL;
    for (int i = 0; i < TR_BLOCKED_CAPACITY; i++) {
        tr_blocked *b = &access->blocked[i];
        if (*b->address && (!strcmp(b->address, address) || !strcmp(b->alias, address))) return b;
    }
    return NULL;
}

// Blocks every page of a device on both networks. The host then closes the
// sessions whose viewer is now TR_DENIED. Fails when the list is full.
static inline bool tr_access_block(tr_access *access, const char *address, const char *alias, uint64_t now) {
    if (!address || !*address || strlen(address) >= 64 || (alias && strlen(alias) >= 64)) return false;
    tr_blocked *b = tr_access_blocked(access, address);
    for (int i = 0; !b && i < TR_BLOCKED_CAPACITY; i++) {
        if (*access->blocked[i].address) continue;
        b = &access->blocked[i];
        memcpy(b->address, address, strlen(address) + 1);
    }
    if (!b) return false;
    if (alias && strcmp(alias, b->address)) memcpy(b->alias, alias, strlen(alias) + 1);
    for (int i = 0; i < TR_ACCESS_CAPACITY; i++) {
        tr_viewer *v = &access->entries[i];
        if (!v->id || (strcmp(v->address, b->address) && strcmp(v->address, b->alias))) continue;
        v->role = TR_DENIED;
        v->expires = now + TR_ACCESS_GRACE_MS;
    }
    return true;
}

static inline bool tr_access_unblock(tr_access *access, const char *address) {
    tr_blocked *b = tr_access_blocked(access, address);
    if (!b) return false;
    // Drop the refused pages too, so the device can come back right away.
    for (int i = 0; i < TR_ACCESS_CAPACITY; i++) {
        tr_viewer *v = &access->entries[i];
        if (v->role == TR_DENIED && (!strcmp(v->address, b->address) || !strcmp(v->address, b->alias)))
            memset(v, 0, sizeof(*v));
    }
    memset(b, 0, sizeof(*b));
    return true;
}

// Only an explicit request can create an entry. Polls never revive an expired
// request. A second page cannot bypass a restriction by changing its key.
static inline tr_viewer *tr_access_request(tr_access *access, const char *address,
                                           bool direct, const char *key, uint64_t now) {
    if (!address || !*address || strlen(address) >= 64 || !key || strlen(key) != 32 ||
        strspn(key, "0123456789abcdef") != 32) return NULL;
    if (tr_access_blocked(access, address)) {
        access->refused.role = TR_DENIED;
        return &access->refused;
    }
    tr_viewer *v = tr_access_find(access, address, direct, key);
    if (v) return v;
    tr_access_role role = access->mode;
    int waiting = 0;
    for (int i = 0; i < TR_ACCESS_CAPACITY; i++) {
        tr_viewer *other = &access->entries[i];
        if (!other->id) {
            if (!v) v = other;
            continue;
        }
        if (other->role == TR_ASK) waiting++;
        if (other->direct == direct && !strcmp(other->address, address) &&
            (other->role == TR_DENIED || (other->role == TR_VIEW && role == TR_CONTROL)))
            role = TR_ASK;
    }
    if (!v || (role == TR_ASK && waiting >= 8)) return NULL;
    if (!access->serial) access->serial = now;
    v->id = ++access->serial;
    memcpy(v->address, address, strlen(address) + 1);
    memcpy(v->key, key, sizeof(v->key));
    v->direct = direct;
    v->role = role;
    v->expires = now + (role == TR_ASK ? TR_ACCESS_WAIT_MS : TR_ACCESS_GRACE_MS);
    return v;
}

static inline bool tr_access_decide(tr_access *access, uint64_t id,
                                    tr_access_role role, uint64_t now) {
    tr_viewer *v = tr_viewer_by_id(access, id);
    if (!v || v->role == TR_DENIED || (!tr_admitted(role) && role != TR_DENIED)) return false;
    v->role = role;
    v->expires = now + TR_ACCESS_GRACE_MS;
    return true;
}

// A native tailnet peer switching direction has no browser grant. The
// control-state handler only closes streams owned by that same tailnet peer.
static inline bool tr_peer_switch(bool direct, const char *method, const char *path, const char *key) {
    return !direct && (!key || !*key) && !strcmp(method, "POST") && !strcmp(path, "/api/control-state");
}

// All other remote APIs (including both file directions, clipboard, display
// management, updates, reverse control and wake) require control permission.
static inline bool tr_access_public(const char *method, const char *path) {
    return (!strcmp(method, "GET") || !strcmp(method, "HEAD")) &&
        (!strcmp(path, "/api/status") || !strcmp(path, "/api/device") || !strcmp(path, "/api/peers") ||
         !strcmp(path, "/api/paths") ||
         !strcmp(path, "/api/control-state"));
}

static inline bool tr_access_permits(tr_access_role role, const char *path) {
    return role == TR_CONTROL || (role == TR_VIEW &&
        (!strcmp(path, "/api/offer") || !strncmp(path, "/api/sessions/", 14)));
}
