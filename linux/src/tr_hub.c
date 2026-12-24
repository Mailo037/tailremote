#include "tr_hub.h"
#include "tr_proc.h"

#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

/* A Hub with missing libraries or without a usable display quits well within this time. */
#define TR_HUB_START_CHECK_MS 1500

static bool find_hub(char *out, size_t cap) {
    char exe[PATH_MAX];
    ssize_t n = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
    if (n > 0) {
        exe[n] = '\0';
        char *slash = strrchr(exe, '/');
        if (slash) {
            *slash = '\0';
            const char *const rel[] = {"tailremote-hub", "../lib/tailremote/tailremote-hub"};
            for (size_t i = 0; i < sizeof(rel) / sizeof(rel[0]); ++i) {
                int len = snprintf(out, cap, "%s/%s", exe, rel[i]);
                if (len > 0 && (size_t)len < cap && tr_proc_find_in_path(out)) return true;
            }
        }
    }
    snprintf(out, cap, "/usr/lib/tailremote/tailremote-hub");
    return tr_proc_find_in_path(out);
}

tr_hub_result_t tr_hub_open(uint16_t port, char *path, size_t cap) {
    if (!find_hub(path, cap)) return TR_HUB_MISSING;

    char port_env[48];
    snprintf(port_env, sizeof(port_env), "TAILREMOTE_PANEL_PORT=%u", (unsigned)port);
    const char *const argv[] = {path, NULL};
    const char *const env[] = {port_env, NULL};
    const int rc = tr_proc_spawn_detached_check(argv, port ? env : NULL, TR_HUB_START_CHECK_MS);
    return rc == 0 ? TR_HUB_OPENED : TR_HUB_FAILED;
}
