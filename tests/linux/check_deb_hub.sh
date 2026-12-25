#!/usr/bin/env bash
# Opens the installed TailRemote package in a headless Wayland session. Needs weston.
set -euo pipefail

HUB=/usr/lib/tailremote/tailremote-hub
test -x "$HUB"
if ldd "$HUB" | grep 'not found'; then exit 1; fi

XDG_RUNTIME_DIR="$(mktemp -d)"
HOME="$(mktemp -d)"
export XDG_RUNTIME_DIR HOME WAYLAND_DISPLAY=tailremote-test
unset DISPLAY
cleanup() {
    pkill -x tailremote-hub || true
    kill "$WESTON" 2>/dev/null || true
}
weston --backend=headless --socket="$WAYLAND_DISPLAY" --idle-time=0 --log="$HOME/weston.log" &
WESTON=$!
trap cleanup EXIT
for _ in $(seq 50); do
    [[ -S "$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY" ]] && break
    sleep 0.2
done
[[ -S "$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY" ]] || { cat "$HOME/weston.log"; exit 1; }

# The command returns once the Hub runs.
timeout 20 tailremote panel
sleep 5
if ! pgrep -x tailremote-hub; then
    echo "The Hub is not running. Direct start:" >&2
    timeout 5 "$HUB" || true
    exit 1
fi
# The web view of a first start can take a while on a busy machine.
for _ in $(seq 50); do
    pgrep -f WebKitWebProcess >/dev/null && break
    sleep 0.5
done
pgrep -f WebKitWebProcess >/dev/null || { echo "The Hub has no web view." >&2; exit 1; }

# A second launch raises the first window instead of opening another one.
timeout 20 tailremote panel
[[ "$(pgrep -xc tailremote-hub)" == 1 ]]

# Commands for use without a window still work.
env -u WAYLAND_DISPLAY tailremote --version
tailremote peers
echo "The installed package opens the Hub."
