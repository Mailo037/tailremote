/* Puts this computer to sleep or shuts it down for a device with full control. systemd-logind decides
 * whether the user of this session may do it. */
#include "tr_host_internal.h"
#include "tr_settings.h"

#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#ifdef TAILREMOTE_HAS_SDBUS
#include <systemd/sd-bus.h>

#define TR_LOGIN1_TIMEOUT_US  2000000ULL
#define TR_POWER_CACHE_MS     60000ULL
#define TR_SLEEP_DELAY_SEC    1
#define TR_AWAKE_PAUSE_SEC    30

/* Calls org.freedesktop.login1.Manager. Returns 0 or a negative errno, with a text in err. */
static int login1_call(const char *method, bool with_flag, char *answer, size_t answer_cap,
                       char *err, size_t err_cap) {
    sd_bus *bus = NULL;
    sd_bus_message *m = NULL, *reply = NULL;
    sd_bus_error e = SD_BUS_ERROR_NULL;
    int r = sd_bus_open_system(&bus);
    if (r >= 0) {
        r = sd_bus_message_new_method_call(bus, &m, "org.freedesktop.login1", "/org/freedesktop/login1",
                                           "org.freedesktop.login1.Manager", method);
    }
    /* false: nobody sits at this computer to answer a password prompt. */
    if (r >= 0 && with_flag) r = sd_bus_message_append(m, "b", 0);
    if (r >= 0) r = sd_bus_call(bus, m, TR_LOGIN1_TIMEOUT_US, &e, &reply);
    if (r >= 0 && answer) {
        const char *text = "";
        r = sd_bus_message_read(reply, "s", &text);
        if (r >= 0) snprintf(answer, answer_cap, "%s", text);
    }
    if (r < 0 && err) {
        snprintf(err, err_cap, "%s", e.message && e.message[0] ? e.message : strerror(-r));
    }
    sd_bus_error_free(&e);
    sd_bus_message_unref(reply);
    sd_bus_message_unref(m);
    sd_bus_flush_close_unref(bus);
    return r < 0 ? r : 0;
}

static bool login1_can(const char *method) {
    char answer[32] = {0};
    return login1_call(method, false, answer, sizeof(answer), NULL, 0) == 0 && strcmp(answer, "yes") == 0;
}

void tr_host_power_support(bool *can_sleep, bool *can_shut_down) {
    static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
    static uint64_t checked_at;
    static bool sleep_ok, shutdown_ok;
    const uint64_t now = tr_host_now_ms();
    pthread_mutex_lock(&mu);
    /* The status is read every few seconds. */
    if (!checked_at || now - checked_at > TR_POWER_CACHE_MS) {
        sleep_ok = login1_can("CanSuspend");
        shutdown_ok = login1_can("CanPowerOff");
        checked_at = now ? now : 1;
    }
    *can_sleep = sleep_ok;
    *can_shut_down = shutdown_ok;
    pthread_mutex_unlock(&mu);
}

/* The lock that keeps this computer awake. -1 while it may sleep. */
static pthread_mutex_t g_awake_mu = PTHREAD_MUTEX_INITIALIZER;
static int g_awake_fd = -1;

static int take_awake_lock(char *err, size_t err_cap) {
    sd_bus *bus = NULL;
    sd_bus_message *reply = NULL;
    sd_bus_error e = SD_BUS_ERROR_NULL;
    int fd = -1;
    int r = sd_bus_open_system(&bus);
    if (r >= 0) {
        r = sd_bus_call_method(bus, "org.freedesktop.login1", "/org/freedesktop/login1",
                               "org.freedesktop.login1.Manager", "Inhibit", &e, &reply, "ssss",
                               "sleep:idle", "TailRemote", "Kept awake in TailRemote", "block");
    }
    if (r >= 0) r = sd_bus_message_read(reply, "h", &fd);
    /* The message owns its descriptor. */
    if (r >= 0 && (fd = fcntl(fd, F_DUPFD_CLOEXEC, 3)) < 0) r = -errno;
    if (r < 0 && err) snprintf(err, err_cap, "%s", e.message && e.message[0] ? e.message : strerror(-r));
    sd_bus_error_free(&e);
    sd_bus_message_unref(reply);
    sd_bus_flush_close_unref(bus);
    return r < 0 ? -1 : fd;
}

bool tr_host_keeps_awake(void) {
    pthread_mutex_lock(&g_awake_mu);
    const bool on = g_awake_fd >= 0;
    pthread_mutex_unlock(&g_awake_mu);
    return on;
}

bool tr_host_keep_awake(bool on, char *err, size_t err_cap) {
    pthread_mutex_lock(&g_awake_mu);
    if (on && g_awake_fd < 0) {
        g_awake_fd = take_awake_lock(err, err_cap);
    } else if (!on && g_awake_fd >= 0) {
        close(g_awake_fd);
        g_awake_fd = -1;
    }
    const bool ok = on == (g_awake_fd >= 0);
    pthread_mutex_unlock(&g_awake_mu);
    return ok;
}

static void *sleep_later(void *arg) {
    (void)arg;
    struct timespec delay = { .tv_sec = TR_SLEEP_DELAY_SEC, .tv_nsec = 0 };
    nanosleep(&delay, NULL); /* the answer has to leave this computer first */
    char err[192] = {0};
    /* The own lock would also stop a sleep the user asked for. */
    const bool awake = tr_host_keeps_awake();
    if (awake) (void)tr_host_keep_awake(false, NULL, 0);
    if (login1_call("Suspend", true, NULL, 0, err, sizeof(err)) != 0) {
        fprintf(stderr, "tailremote: could not sleep: %s\n", err);
    }
    if (awake) {
        /* logind answers before the computer sleeps. This goes on after it woke up. */
        struct timespec pause = { .tv_sec = TR_AWAKE_PAUSE_SEC, .tv_nsec = 0 };
        nanosleep(&pause, NULL);
        if (tr_settings_load_keep_awake() && !tr_host_keep_awake(true, err, sizeof(err))) {
            fprintf(stderr, "tailremote: could not stay awake: %s\n", err);
        }
    }
    return NULL;
}

static int power_sleep(char *err, size_t err_cap) {
    pthread_t thread;
    if (pthread_create(&thread, NULL, sleep_later, NULL) != 0) {
        snprintf(err, err_cap, "Could not start sleep.");
        return -1;
    }
    pthread_detach(thread);
    return 0;
}

static int power_shut_down(char *err, size_t err_cap) {
    return login1_call("PowerOff", true, NULL, 0, err, err_cap);
}
#else
void tr_host_power_support(bool *can_sleep, bool *can_shut_down) {
    *can_sleep = false;
    *can_shut_down = false;
}

bool tr_host_keeps_awake(void) { return false; }

bool tr_host_keep_awake(bool on, char *err, size_t err_cap) {
    if (err) snprintf(err, err_cap, "Not supported.");
    return !on;
}

static int power_sleep(char *err, size_t err_cap) {
    snprintf(err, err_cap, "Not supported.");
    return -1;
}

static int power_shut_down(char *err, size_t err_cap) { return power_sleep(err, err_cap); }
#endif

void tr_host_handle_power(tailhttp_conn_t *conn, const tailhttp_req_t *req) {
    tr_jv_t *body = tr_json_parse(req->body ? req->body : "", req->body_len);
    const char *action = tr_jv_is_obj(body) ? tr_jv_str(tr_jv_get(body, "action"), "") : "";
    const bool sleep = strcmp(action, "sleep") == 0;
    const bool shut_down = strcmp(action, "shutdown") == 0;
    tr_json_free(body);
    if (!sleep && !shut_down) {
        tailhttp_send_error(conn, 400, "Expected sleep or shutdown", "invalid", false);
        return;
    }
    bool can_sleep = false, can_shut_down = false;
    tr_host_power_support(&can_sleep, &can_shut_down);
    if (sleep ? !can_sleep : !can_shut_down) {
        tailhttp_send_error(conn, 409, sleep ? "This computer cannot sleep, or your user may not do it."
                                             : "Your user may not shut down this computer.",
                            "unsupported", false);
        return;
    }
    char err[192] = {0};
    if ((sleep ? power_sleep(err, sizeof(err)) : power_shut_down(err, sizeof(err))) != 0) {
        tailhttp_send_error(conn, 409, err, NULL, false);
        return;
    }
    static const char ok[] = "{\"ok\":true}";
    tailhttp_send_json(conn, 200, ok, sizeof(ok) - 1, NULL);
}

void tr_host_handle_awake(tailhttp_conn_t *conn, const tailhttp_req_t *req) {
    tr_jv_t *body = tr_json_parse(req->body ? req->body : "", req->body_len);
    const tr_jv_t *value = tr_jv_is_obj(body) ? tr_jv_get(body, "on") : NULL;
    const bool valid = tr_jv_is_bool(value);
    const bool on = tr_jv_bool(value, false);
    tr_json_free(body);
    if (!valid) {
        tailhttp_send_error(conn, 400, "Expected on", "invalid", false);
        return;
    }
    char err[192] = {0};
    if (!tr_host_keep_awake(on, err, sizeof(err))) {
        tailhttp_send_error(conn, 409, err, NULL, false);
        return;
    }
    if (!tr_settings_save_keep_awake(on)) {
        tailhttp_send_error(conn, 500, "Could not save the setting.", NULL, false);
        return;
    }
    char ok[40];
    int n = snprintf(ok, sizeof(ok), "{\"ok\":true,\"awake\":%s}", on ? "true" : "false");
    tailhttp_send_json(conn, 200, ok, (size_t)n, NULL);
}
