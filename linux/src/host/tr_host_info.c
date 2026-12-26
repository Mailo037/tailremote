/* Memory, storage and Tailscale version of this computer, for a device with full control. */
#include "tr_host_internal.h"
#include "tr_tailscale.h"
#include "util/tr_diag.h"

#include <ctype.h>
#include <dirent.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/statvfs.h>
#include <time.h>

#define TR_LOAD_SAMPLE_MS      250
#define TR_PROGRESS_TRIES      10
#define TR_PROGRESS_WAIT_MS    300
#define TR_POWER_SUPPLY_DIR    "/sys/class/power_supply"

static void wait_ms(long ms) {
    struct timespec ts = { .tv_sec = ms / 1000, .tv_nsec = (ms % 1000) * 1000000L };
    nanosleep(&ts, NULL);
}

/* Reads the first line of a file without its line break. */
static bool read_line(const char *path, char *out, size_t cap) {
    out[0] = '\0';
    FILE *f = fopen(path, "re");
    if (!f) return false;
    const bool ok = fgets(out, (int)cap, f) != NULL;
    fclose(f);
    out[strcspn(out, "\n")] = '\0';
    return ok;
}

static void write_memory(tr_jb_t *jb) {
    FILE *f = fopen("/proc/meminfo", "re");
    if (!f) return;
    char line[256];
    unsigned long long total = 0, available = 0;
    while (fgets(line, sizeof(line), f)) {
        (void)sscanf(line, "MemTotal: %llu kB", &total);
        (void)sscanf(line, "MemAvailable: %llu kB", &available);
    }
    fclose(f);
    if (!total) return;
    tr_jb_kv_obj_begin(jb, "memory");
    tr_jb_kv_uint(jb, "total", total * 1024);
    tr_jb_kv_uint(jb, "free", available * 1024);
    tr_jb_obj_end(jb);
}

static bool cpu_times(unsigned long long *total, unsigned long long *idle) {
    char line[256];
    unsigned long long t[8] = {0};
    if (!read_line("/proc/stat", line, sizeof(line)) ||
        sscanf(line, "cpu %llu %llu %llu %llu %llu %llu %llu %llu",
               &t[0], &t[1], &t[2], &t[3], &t[4], &t[5], &t[6], &t[7]) < 5) {
        return false;
    }
    *total = 0;
    for (size_t i = 0; i < 8; ++i) *total += t[i];
    *idle = t[3] + t[4]; /* idle and waiting for a drive */
    return true;
}

static void write_cpu(tr_jb_t *jb) {
    tr_jb_kv_obj_begin(jb, "cpu");
    FILE *f = fopen("/proc/cpuinfo", "re");
    char line[256];
    while (f && fgets(line, sizeof(line), f)) {
        const char *colon = strncmp(line, "model name", 10) == 0 ? strchr(line, ':') : NULL;
        if (!colon) continue;
        line[strcspn(line, "\n")] = '\0';
        for (++colon; isspace((unsigned char)*colon); ++colon) {}
        tr_jb_kv_str(jb, "name", colon);
        break;
    }
    if (f) fclose(f);
    unsigned long long total[2], idle[2];
    if (cpu_times(&total[0], &idle[0])) {
        wait_ms(TR_LOAD_SAMPLE_MS);
        if (cpu_times(&total[1], &idle[1]) && total[1] > total[0] && idle[1] >= idle[0]) {
            const double load = 1.0 - (double)(idle[1] - idle[0]) / (double)(total[1] - total[0]);
            tr_jb_kv_double(jb, "load", load < 0 ? 0 : load);
        }
    }
    tr_jb_obj_end(jb);
}

static void write_battery(tr_jb_t *jb) {
    DIR *dir = opendir(TR_POWER_SUPPLY_DIR);
    if (!dir) return;
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        /* Mice and keyboards are listed here with other names. */
        if (strncmp(entry->d_name, "BAT", 3) != 0) continue;
        char path[PATH_MAX], value[64];
        snprintf(path, sizeof(path), TR_POWER_SUPPLY_DIR "/%s/capacity", entry->d_name);
        if (!read_line(path, value, sizeof(value))) continue;
        const int percent = atoi(value);
        snprintf(path, sizeof(path), TR_POWER_SUPPLY_DIR "/%s/status", entry->d_name);
        (void)read_line(path, value, sizeof(value));
        tr_jb_kv_obj_begin(jb, "battery");
        tr_jb_kv_int(jb, "percent", percent < 0 ? 0 : percent > 100 ? 100 : percent);
        tr_jb_kv_bool(jb, "charging", value[0] && strcmp(value, "Discharging") != 0);
        tr_jb_obj_end(jb);
        break;
    }
    closedir(dir);
}

static bool same_drive(const struct statvfs *a, const struct statvfs *b) {
    return a->f_fsid == b->f_fsid || (a->f_blocks == b->f_blocks && a->f_bavail == b->f_bavail);
}

static void write_disk(tr_jb_t *jb, const char *path, const struct statvfs *fs) {
    tr_jb_obj_begin(jb);
    tr_jb_kv_str(jb, "name", path);
    tr_jb_kv_uint(jb, "total", (uint64_t)fs->f_blocks * fs->f_frsize);
    tr_jb_kv_uint(jb, "free", (uint64_t)fs->f_bavail * fs->f_frsize);
    tr_jb_obj_end(jb);
}

static void write_disks(tr_jb_t *jb) {
    struct statvfs root, home;
    tr_jb_kv_arr_begin(jb, "disks");
    const bool has_root = statvfs("/", &root) == 0 && root.f_blocks;
    if (has_root) write_disk(jb, "/", &root);
    if (statvfs("/home", &home) == 0 && home.f_blocks && !(has_root && same_drive(&root, &home))) {
        write_disk(jb, "/home", &home);
    }
    tr_jb_arr_end(jb);
}

/* The last step of a running update as Tailscale tells it, or an empty text. */
static void update_step(char *out, size_t cap) {
    static const char *const args[] = { "debug", "localapi", "GET", "v0/update/progress", NULL };
    out[0] = '\0';
    char *raw = NULL;
    size_t len = 0;
    if (tr_tailscale_run(args, &raw, &len) == 0 && raw) {
        tr_jv_t *steps = tr_json_parse(raw, len);
        const size_t count = tr_jv_is_arr(steps) ? tr_jv_len(steps) : 0;
        if (count) snprintf(out, cap, "%s", tr_jv_str(tr_jv_get(tr_jv_at(steps, count - 1), "status"), ""));
        tr_json_free(steps);
    }
    free(raw);
}

static const char *tailscale_state(void) {
    if (!tr_tailscale_is_installed()) return "missing";
    tr_ts_status_t *ts = calloc(1, sizeof(*ts));
    if (!ts) return "unknown";
    const char *state = "off";
    if (tr_tailscale_query(ts, 0) == 0) state = "on";
    else if (strcmp(ts->backend_state, "Starting") == 0) state = "starting";
    else if (strcmp(ts->backend_state, "NeedsLogin") == 0) state = "signin";
    free(ts);
    return state;
}

static void write_tailscale(tr_jb_t *jb) {
    static const char *const with_latest[] = { "version", "--json", "--upstream", NULL };
    static const char *const installed_only[] = { "version", "--json", NULL };
    const char *state = tailscale_state();
    tr_jb_kv_obj_begin(jb, "tailscale");
    tr_jb_kv_str(jb, "state", state);
    if (strcmp(state, "missing") != 0) {
        char *raw = NULL;
        size_t len = 0;
        if (tr_tailscale_run(with_latest, &raw, &len) != 0) {
            /* Without internet only the installed version is known. */
            free(raw);
            raw = NULL;
            if (tr_tailscale_run(installed_only, &raw, &len) != 0) {
                free(raw);
                raw = NULL;
            }
        }
        tr_jv_t *doc = raw ? tr_json_parse(raw, len) : NULL;
        free(raw);
        if (tr_jv_is_obj(doc)) {
            char step[32];
            update_step(step, sizeof(step));
            tr_jb_kv_str(jb, "version", tr_jv_str(tr_jv_get(doc, "majorMinorPatch"), ""));
            tr_jb_kv_str(jb, "latest", tr_jv_str(tr_jv_get(doc, "upstream"), ""));
            tr_jb_kv_bool(jb, "canUpdate", true);
            tr_jb_kv_bool(jb, "updating", strcmp(step, "UpdateInProgress") == 0);
            tr_jb_kv_bool(jb, "updateFailed", strcmp(step, "UpdateFailed") == 0);
        }
        tr_json_free(doc);
    }
    tr_jb_obj_end(jb);
}

void tr_host_handle_system(tailhttp_conn_t *conn) {
    tr_jb_t jb;
    tr_jb_init(&jb, 1024);
    tr_jb_obj_begin(&jb);
    char text[256];
    tr_diag_read_os_release(NULL, text, sizeof(text));
    if (text[0]) tr_jb_kv_str(&jb, "os", text);
    if (read_line("/proc/uptime", text, sizeof(text))) tr_jb_kv_uint(&jb, "uptime", strtoull(text, NULL, 10));
    write_memory(&jb);
    write_cpu(&jb);
    write_battery(&jb);
    write_disks(&jb);
#ifdef TAILREMOTE_HAS_SDBUS
    tr_jb_kv_bool(&jb, "awake", tr_host_keeps_awake());
#endif
    write_tailscale(&jb);
    tr_jb_obj_end(&jb);
    size_t len = 0;
    char *json = tr_jb_take(&jb, &len);
    if (!json) {
        tailhttp_send_error(conn, 500, "Out of memory", NULL, false);
        return;
    }
    tailhttp_send_json(conn, 200, json, len, NULL);
    free(json);
}

void tr_host_handle_tailscale_update(tailhttp_conn_t *conn) {
    static const char *const install[] = { "debug", "localapi", "POST", "v0/update/install", NULL };
    static const char ok[] = "{\"ok\":true}";
    if (!tr_tailscale_is_installed()) {
        tailhttp_send_error(conn, 409, "Tailscale is not installed.", "unsupported", false);
        return;
    }
    char step[32];
    update_step(step, sizeof(step));
    if (strcmp(step, "UpdateInProgress") != 0) {
        char *raw = NULL;
        size_t len = 0;
        const int rc = tr_tailscale_run(install, &raw, &len);
        free(raw);
        if (rc != 0) {
            tailhttp_send_error(conn, 409,
                                "Tailscale refused the update. Your user may have to be its operator: "
                                "sudo tailscale set --operator=$USER", "unsupported", false);
            return;
        }
        /* The progress tells whether the update really started. */
        step[0] = '\0';
        for (int i = 0; i < TR_PROGRESS_TRIES && !step[0]; ++i) {
            update_step(step, sizeof(step));
            if (!step[0]) wait_ms(TR_PROGRESS_WAIT_MS);
        }
        if (!step[0]) {
            tailhttp_send_error(conn, 409, "Tailscale did not start the update.", "unsupported", false);
            return;
        }
        if (strcmp(step, "UpdateFailed") == 0) {
            tailhttp_send_error(conn, 500, "Tailscale could not install the update.", "update-failed", false);
            return;
        }
    }
    tailhttp_send_json(conn, 200, ok, sizeof(ok) - 1, NULL);
}
