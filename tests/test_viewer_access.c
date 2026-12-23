#include "../shared/viewer_access.h"
#include <stdio.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "%d: %s\n", __LINE__, #test); return 1; } } while (0)

int main(void) {
    tr_access a = {0};
    const char *addr = "100.64.0.2";
    const char *key = "0123456789abcdef0123456789abcdef";
    const char *second = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    uint64_t now = 100;
    CHECK(!tr_access_request(&a, addr, false, "bad", now));
    CHECK(!tr_access_request(&a, "", false, key, now));
    tr_viewer *v = tr_access_request(&a, addr, false, key, now);
    CHECK(v && v->id && v->role == TR_CONTROL);
    uint64_t id = v->id;
    CHECK(tr_access_request(&a, addr, false, key, now) == v);
    CHECK(!tr_access_find(&a, addr, true, key));
    CHECK(!tr_access_find(&a, addr, false, second));
    CHECK(!tr_access_find(&a, "100.64.0.3", false, key));
    CHECK(tr_access_decide(&a, id, TR_VIEW, now));
    CHECK(!tr_access_decide(&a, id, TR_ASK, now));
    CHECK(!tr_access_permits(v->role, "/api/clipboard"));
    CHECK(!tr_access_permits(v->role, "/api/files/download"));
    CHECK(!tr_access_permits(v->role, "/api/displays"));
    CHECK(tr_access_permits(v->role, "/api/sessions/id/stats"));
    CHECK(tr_access_permits(v->role, "/api/offer"));
    CHECK(tr_access_request(&a, addr, false, second, now)->role == TR_ASK);
    CHECK(tr_access_request(&a, addr, true, key, now)->role == TR_CONTROL);
    tr_access_revoke_direct(&a);
    CHECK(!tr_access_find(&a, addr, true, key));
    now += TR_ACCESS_WAIT_MS;
    tr_access_live(&a, id, now);
    tr_access_expire(&a, now);
    CHECK(!tr_access_find(&a, addr, false, second));
    CHECK(tr_access_decide(&a, id, TR_DENIED, now));
    CHECK(!tr_access_decide(&a, id, TR_CONTROL, now));
    CHECK(tr_access_request(&a, addr, false, key, now)->role == TR_DENIED);
    CHECK(tr_access_request(&a, addr, false, second, now)->role == TR_ASK);
    tr_access_expire(&a, now + TR_ACCESS_WAIT_MS);
    CHECK(!tr_viewer_by_id(&a, id));

    a.mode = TR_ASK;
    for (unsigned i = 0; i < 8; i++) {
        char k[33];
        snprintf(k, sizeof(k), "%032u", i);
        v = tr_access_request(&a, addr, false, k, now);
        CHECK(v && v->id != id && !tr_access_permits(v->role, "/api/offer"));
    }
    CHECK(!tr_access_request(&a, addr, false, key, now));
    CHECK(!tr_peer_switch(true, "POST", "/api/control-state", NULL));
    CHECK(!tr_peer_switch(false, "POST", "/api/control-state", key));
    CHECK(tr_peer_switch(false, "POST", "/api/control-state", NULL));

    /* A block covers both networks, every page key and the other address family. */
    tr_access b = {0};
    const char *v6 = "fd7a:115c:a1e0::2";
    v = tr_access_request(&b, addr, false, key, now);
    tr_viewer *lan = tr_access_request(&b, addr, true, second, now);
    CHECK(v && lan && v->role == TR_CONTROL && lan->role == TR_CONTROL);
    CHECK(tr_access_block(&b, addr, v6, now));
    CHECK(v->role == TR_DENIED && lan->role == TR_DENIED);
    tr_access_expire(&b, now + TR_ACCESS_WAIT_MS);
    b.mode = TR_CONTROL;
    for (int i = 0; i < 2 * TR_ACCESS_CAPACITY; i++) {
        char k[33];
        snprintf(k, sizeof(k), "%032x", i);
        CHECK(tr_access_request(&b, i & 1 ? addr : v6, i & 2, k, now)->role == TR_DENIED);
    }
    CHECK(!tr_access_find(&b, addr, false, "00000000000000000000000000000001"));
    CHECK(tr_access_request(&b, "100.64.0.9", false, key, now)->role == TR_CONTROL);
    CHECK(tr_access_block(&b, v6, NULL, now) && !*b.blocked[1].address);
    CHECK(tr_access_unblock(&b, v6) && !tr_access_unblock(&b, addr));
    CHECK(tr_access_request(&b, addr, false, key, now)->role == TR_CONTROL);
    for (int i = 0; i < TR_BLOCKED_CAPACITY; i++) {
        char a4[32];
        snprintf(a4, sizeof(a4), "10.0.0.%d", i);
        CHECK(tr_access_block(&b, a4, NULL, now));
    }
    CHECK(!tr_access_block(&b, "10.0.1.1", NULL, now));
    return 0;
}
