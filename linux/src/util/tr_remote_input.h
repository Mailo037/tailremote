#pragma once

/* Wayland does not tell a client whether a click came from a virtual pointer, and the Hub
 * runs in its own process. The host therefore notes when it injects a press, and the Hub
 * (hub/src-tauri/src/linux.rs) ignores presses that arrive right after one, so viewers cannot
 * change their own access. */

/* Called by the host right before it injects a button or key press. */
void tr_remote_input_mark(void);
