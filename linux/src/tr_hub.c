#include "tr_hub.h"
#include "tr_proc.h"

#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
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

bool tr_hub_is_command(const char *name) {
    static const char *const names[] = {"devices", "info", "connect", "ssh", "update"};
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i) {
        if (strcmp(name, names[i]) == 0) return true;
    }
    return false;
}

int tr_hub_run_command(int argc, char **argv) {
    char hub[PATH_MAX + 64];
    if (!find_hub(hub, sizeof(hub))) {
        fprintf(stderr, "Error: tailremote-hub is not installed. Reinstall the TailRemote package.\n");
        return 1;
    }
    char **args = calloc((size_t)argc + 3, sizeof(*args));
    if (!args) return 1;
    args[0] = hub;
    args[1] = "cli";
    memcpy(args + 2, argv, (size_t)argc * sizeof(*args));
    execv(hub, args);
    fprintf(stderr, "Error: Could not start %s: %s\n", hub, strerror(errno));
    free(args);
    return 1;
}
