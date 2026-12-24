/* Tailscale state mapping, and the turn-on flow against fake programs. */
#include "tr_panel_state.h"
#include "tr_panel_ts_turnon.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define CHECK(cond)                                                             \
    do {                                                                        \
        if (!(cond)) {                                                          \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);     \
            exit(1);                                                            \
        }                                                                       \
    } while (0)

static char g_dir[] = "/tmp/tr-panel-ts-XXXXXX";
static char g_ts[64], g_systemctl[64], g_pkexec[64], g_opener[64];

static void test_states(void) {
    CHECK(tr_panel_ts_state_from_backend("Running") == TR_TS_STATE_ON);
    CHECK(tr_panel_ts_state_from_backend("Starting") == TR_TS_STATE_STARTING);
    CHECK(tr_panel_ts_state_from_backend("Stopped") == TR_TS_STATE_OFF);
    CHECK(tr_panel_ts_state_from_backend("NoState") == TR_TS_STATE_OFF);
    CHECK(tr_panel_ts_state_from_backend("NeedsLogin") == TR_TS_STATE_SIGN_IN);
    CHECK(tr_panel_ts_state_from_backend("NeedsMachineAuth") == TR_TS_STATE_UNKNOWN);
    CHECK(tr_panel_ts_state_from_backend(NULL) == TR_TS_STATE_UNKNOWN);

    static tr_panel_state_t st;
    char text[32];
    bool warn = false;
    CHECK(tr_panel_share_mode(&st) == TR_SHARE_WAITING); /* nothing known yet */
    CHECK(!tr_panel_ts_state_label(&st)[0]);
    st.host_running = true;
    snprintf(st.url, sizeof(st.url), "https://x.ts.net:7443");
    CHECK(tr_panel_share_mode(&st) == TR_SHARE_LINK); /* the host says it is shared */
    CHECK(tr_panel_title_status(&st, text, sizeof(text)) == TR_TITLE_READY && strcmp(text, "Ready") == 0);

    st.ts_state = TR_TS_STATE_OFF;
    CHECK(tr_panel_share_mode(&st) == TR_SHARE_TS_ACTION);
    CHECK(strcmp(tr_panel_ts_state_label(&st), "Tailscale off") == 0);
    CHECK(strcmp(tr_panel_ts_button_label(&st), "Turn on Tailscale") == 0);
    CHECK(strcmp(tr_panel_share_hint(&st, &warn), "Not reachable over Tailscale right now") == 0 && !warn);
    CHECK(tr_panel_title_status(&st, text, sizeof(text)) == TR_TITLE_OFFLINE);
    st.direct_enabled = true;
    CHECK(tr_panel_title_status(&st, text, sizeof(text)) == TR_TITLE_LAN_ONLY && strcmp(text, "LAN only") == 0);
    snprintf(st.direct_error, sizeof(st.direct_error), "port in use");
    CHECK(tr_panel_title_status(&st, text, sizeof(text)) == TR_TITLE_OFFLINE);
    st.direct_error[0] = '\0';
    st.active_sessions = 2;
    CHECK(tr_panel_title_status(&st, text, sizeof(text)) == TR_TITLE_CONNECTED && strcmp(text, "2 connected") == 0);
    st.host_running = false;
    CHECK(tr_panel_title_status(&st, text, sizeof(text)) == TR_TITLE_NO_DISPLAY);

    st.ts_turn_on_failed = true;
    CHECK(strncmp(tr_panel_share_hint(&st, &warn), "Couldn", 6) == 0 && warn);
    st.ts_turning_on = true;
    CHECK(strcmp(tr_panel_ts_button_label(&st), "Turning on…") == 0);
    CHECK(strcmp(tr_panel_ts_state_label(&st), "Tailscale is connecting…") == 0);
    (void)tr_panel_share_hint(&st, &warn);
    CHECK(!warn && !tr_panel_ts_is_on(&st));
    st.ts_turning_on = false;
    st.ts_state = TR_TS_STATE_MISSING;
    CHECK(strcmp(tr_panel_ts_button_label(&st), "Install Tailscale") == 0);
    st.ts_state = TR_TS_STATE_SIGN_IN;
    CHECK(strcmp(tr_panel_ts_button_label(&st), "Sign in to Tailscale") == 0);
    CHECK(strcmp(tr_panel_ts_state_label(&st), "Signed out of Tailscale") == 0);
    st.ts_state = TR_TS_STATE_STARTING;
    CHECK(tr_panel_share_mode(&st) == TR_SHARE_WAITING);
    st.ts_state = TR_TS_STATE_ON;
    snprintf(st.network_error, sizeof(st.network_error), "serve failed");
    CHECK(tr_panel_share_mode(&st) == TR_SHARE_AI_FIX);
    st.ts_settle_until_ms = 1;
    CHECK(tr_panel_share_mode(&st) == TR_SHARE_WAITING);
}

static void script(char *path, const char *name, const char *body) {
    snprintf(path, 64, "%s/%s", g_dir, name);
    FILE *f = fopen(path, "w");
    CHECK(f && fprintf(f, "#!/bin/sh\ncd %s\n%s", g_dir, body) > 0 && fclose(f) == 0);
    CHECK(chmod(path, 0700) == 0);
}

static void sh(const char *cmd) {
    char full[512];
    snprintf(full, sizeof(full), "cd %s && %s", g_dir, cmd);
    CHECK(system(full) == 0);
}

static bool logged(const char *line) {
    char full[512];
    snprintf(full, sizeof(full), "grep -qxF -- '%s' %s/log", line, g_dir);
    return system(full) == 0;
}

/* `state` holds the fake backend state; `up` is what the fake `tailscale up` does. */
static tr_ts_turn_on_result_t run(const char *state, const char *up, int timeout_ms, bool with_pkexec) {
    char body[1024];
    snprintf(body, sizeof(body), "rm -f log url; touch log; echo %s > state", state);
    sh(body);
    snprintf(body, sizeof(body),
             "if [ \"$1\" = status ]; then\n"
             "  s=$(cat state)\n"
             "  [ $s = Down ] && { echo 'failed to connect to local tailscaled; it does not appear to be running' >&2; exit 1; }\n"
             "  echo \"{\\\"BackendState\\\":\\\"$s\\\",\\\"AuthURL\\\":\\\"$(cat url 2>/dev/null)\\\"}\"; exit 0\n"
             "fi\n"
             "echo \"tailscale $*\" >> log\n%s\n", up);
    script(g_ts, "tailscale", body);
    tr_ts_tools_t tools = { g_ts, g_systemctl, with_pkexec ? g_pkexec : NULL, g_opener, timeout_ms, 5000, 20 };
    atomic_bool cancel = false;
    tr_ts_turn_on_result_t out;
    tr_panel_ts_turn_on(&tools, &cancel, &out);
    return out;
}

static void test_turn_on(void) {
    script(g_systemctl, "systemctl", "echo \"systemctl $*\" >> log\necho Stopped > state\n");
    script(g_pkexec, "pkexec", "echo \"pkexec $*\" >> log\nAS_ROOT=1 exec \"$@\"\n");
    script(g_opener, "opener", "echo \"open $1\" >> log\n");

    tr_ts_turn_on_result_t r = run("Stopped", "echo Running > state", 5000, true);
    CHECK(r.state == TR_TS_STATE_ON && logged("tailscale up")); /* exactly "up", never a flag */
    CHECK(!logged("systemctl start tailscaled"));

    r = run("Down", "echo Running > state", 5000, true);
    CHECK(r.state == TR_TS_STATE_ON && logged("systemctl start tailscaled") && logged("tailscale up"));

    /* Signed out: `up` blocks, the sign-in page opens and the flow returns at once. */
    r = run("NeedsLogin", "echo https://login.tailscale.com/a/1 > url\nexec sleep 30", 5000, true);
    CHECK(r.state == TR_TS_STATE_SIGN_IN && r.sign_in_opened);
    usleep(200000);
    CHECK(logged("open https://login.tailscale.com/a/1"));

    /* Only https pages are opened. */
    r = run("NeedsLogin", "echo file:///etc/passwd > url\nexec sleep 30", 5000, true);
    CHECK(!r.sign_in_opened);

    const char *needs_root =
        "[ \"$AS_ROOT\" ] || { echo 'Access denied: prefs write access denied' >&2; exit 1; }\necho Running > state";
    r = run("Stopped", needs_root, 5000, true);
    CHECK(r.state == TR_TS_STATE_ON);
    r = run("Stopped", needs_root, 5000, false);
    CHECK(r.state == TR_TS_STATE_OFF && !r.sign_in_opened);

    /* Other failures do not ask for an administrator. */
    r = run("Stopped", "echo 'no such luck' >&2; exit 1", 5000, true);
    CHECK(r.state == TR_TS_STATE_OFF);
    sh("! grep -q pkexec log");

    r = run("Stopped", "exec sleep 30", 200, true); /* timeout */
    CHECK(r.state == TR_TS_STATE_OFF);

    script(g_systemctl, "systemctl",
           "echo \"systemctl $*\" >> log\n"
           "[ \"$AS_ROOT\" ] || { echo 'Interactive authentication required.' >&2; exit 1; }\n"
           "echo Stopped > state\n");
    r = run("Down", "echo Running > state", 5000, true);
    CHECK(r.state == TR_TS_STATE_ON);
    script(g_systemctl, "systemctl", "echo 'Unit tailscaled.service not found.' >&2; exit 5\n");
    r = run("Down", "echo Running > state", 5000, true);
    CHECK(r.state == TR_TS_STATE_OFF);
    sh("! grep -q pkexec log");

    static tr_ts_status_t status;
    bool down = true;
    CHECK(tr_panel_ts_probe(NULL, &status, &down) == TR_TS_STATE_MISSING && !down);
    script(g_ts, "tailscale", "echo oops >&2; exit 1\n");
    CHECK(tr_panel_ts_probe(g_ts, &status, &down) == TR_TS_STATE_UNKNOWN && !down);
}

int main(void) {
    test_states();
    CHECK(mkdtemp(g_dir));
    test_turn_on();
    char cleanup[128];
    snprintf(cleanup, sizeof(cleanup), "rm -rf '%s'", g_dir);
    CHECK(system(cleanup) == 0);
    puts("test_panel_tailscale: all checks passed");
    return 0;
}
