#pragma once

#include <stdbool.h>

/* Wayland does not tell a client whether a click came from a virtual pointer, and the panel
 * runs in its own process. The host therefore notes when it injects a press, and the panel
 * ignores presses that arrive right after one, so viewers cannot change their own access. */

/* Called by the host right before it injects a button or key press. */
void tr_remote_input_mark(void);

/* Called by the panel for each press. True when the press most likely came from a viewer. */
bool tr_remote_input_recent(void);
