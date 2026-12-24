#include "tr_host_internal.h"

#include <stdio.h>
#include <string.h>

bool tr_host_is_short_direct_token(const char *token) {
    if (!token) return false;
    size_t len = strlen(token);
    if (len != TR_SHORT_DIRECT_TOKEN_LEN) return false;
    for (size_t i = 0; i < len; ++i) {
        if (!strchr(TR_CROCKFORD_ALPHABET, token[i])) return false;
    }
    return true;
}

void tr_host_format_direct_share_url(const char *ip, uint16_t port, const char *token,
                                     char *out, size_t cap) {
    if (!out || cap == 0) return;
    if (tr_host_is_short_direct_token(token)) {
        snprintf(out, cap, "http://%s:%u/t/%s", ip, (unsigned)port, token);
    } else {
        snprintf(out, cap, "http://%s:%u/?token=%s", ip, (unsigned)port, token);
    }
}

static const char *address_kind(const char *ip) {
    unsigned a = 0, b = 0;
    if (sscanf(ip, "%u.%u.", &a, &b) != 2) return "";
    if (a == 100 && b >= 64 && b <= 127) return "VPN ";
    if (a == 192 && b == 168) return "LAN ";
    return "";
}

void tr_host_write_direct_addresses(tr_jb_t *jb, char ips[][64], size_t count,
                                    uint16_t port, const char *token) {
    tr_jb_kv_arr_begin(jb, "addresses");
    for (size_t i = 0; i < count; ++i) {
        char buf[512];
        tr_jb_obj_begin(jb);
        tr_jb_kv_str(jb, "address", ips[i]);
        snprintf(buf, sizeof(buf), "%s%s", address_kind(ips[i]), ips[i]);
        tr_jb_kv_str(jb, "label", buf);
        snprintf(buf, sizeof(buf), "http://%s:%u", ips[i], (unsigned)port);
        tr_jb_kv_str(jb, "url", buf);
        if (token && token[0]) {
            tr_host_format_direct_share_url(ips[i], port, token, buf, sizeof(buf));
            tr_jb_kv_str(jb, "shareUrl", buf);
            /* Upper case keeps the QR code in the smaller alphanumeric mode. */
            if (tr_host_is_short_direct_token(token)) {
                snprintf(buf, sizeof(buf), "HTTP://%s:%u/T/%s", ips[i], (unsigned)port, token);
            }
            tr_jb_kv_str(jb, "qrUrl", buf);
        }
        tr_jb_obj_end(jb);
    }
    tr_jb_arr_end(jb);
}
