/* Puts this computer to sleep or shuts it down for a device with full control. systemd-logind decides
 * whether the user of this session may do it. */
#include "tr_host_internal.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef TAILREMOTE_HAS_SDBUS
#include <systemd/sd-bus.h>

#define TR_LOGIN1_TIMEOUT_US  2000000ULL
#define TR_POWER_CACHE_MS     60000ULL
#define TR_SLEEP_DELAY_SEC    1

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

static void *sleep_later(void *arg) {
    (void)arg;
    struct timespec delay = { .tv_sec = TR_SLEEP_DELAY_SEC, .tv_nsec = 0 };
    nanosleep(&delay, NULL); /* the answer has to leave this computer first */
    char err[192] = {0};
    if (login1_call("Suspend", true, NULL, 0, err, sizeof(err)) != 0) {
        fprintf(stderr, "tailremote: could not sleep: %s\n", err);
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
