#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <sys/types.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    bool detected;
    char theme_name[64];
    char bg[16];
    char fg[16];
    char accent[16];
    char surface[16];
    char color1[16]; /* red / destructive */
    char color2[16]; /* green / emerald */
    char color3[16]; /* yellow / warning */
    char color4[16]; /* blue */
    char color8[16]; /* muted / bright black */
} tr_omarchy_theme_t;

/* Read Omarchy current theme colors.toml if present. */
bool tr_omarchy_read_theme(tr_omarchy_theme_t *out);

/* Emit a lightweight desktop notification (mako / notify-send) when available. */
int tr_omarchy_notify(const char *title, const char *body);

typedef struct {
    pid_t pid;
    int pipe_fd;
} tr_sleep_inhibit_t;

void tr_sleep_inhibit_init(tr_sleep_inhibit_t *inh);
void tr_sleep_inhibit_set(tr_sleep_inhibit_t *inh, bool active);

#ifdef __cplusplus
}
#endif
