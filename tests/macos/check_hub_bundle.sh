#!/bin/bash
# Checks the Hub inside a built TailRemote.app. With --launch, also starts the app (needs a desktop session).
set -euo pipefail

app=$1
hub="$app/Contents/Helpers/TailRemoteHub.app"
test -x "$hub/Contents/MacOS/TailRemoteHub"
codesign --verify --strict "$hub"
codesign --verify --deep --strict "$app"
plist() { /usr/libexec/PlistBuddy -c "Print :$2" "$1/Contents/Info.plist"; }
[[ "$(plist "$hub" CFBundleIdentifier)" == com.tailremote.hub ]]
[[ "$(plist "$hub" CFBundleShortVersionString)" == "$(plist "$app" CFBundleShortVersionString)" ]]
echo "The Hub is in the app and both are signed."
[[ "${2:-}" == --launch ]] || exit 0

open "$app"
trap 'pkill -x TailRemote || true; pkill -x TailRemoteHub || true' EXIT
key_file="$HOME/Library/Application Support/TailRemote/local.key"
status() {
    curl -fsS -m 5 -H "X-TailRemote-Local: $(cat "$key_file")" http://127.0.0.1:17581/api/status
}
for _ in $(seq 30); do
    if pgrep -x TailRemoteHub >/dev/null && status >/dev/null 2>&1; then break; fi
    sleep 1
done
pgrep -x TailRemoteHub >/dev/null || { echo "The app did not open the Hub." >&2; exit 1; }
status | python3 -c '
import json, sys
s = json.load(sys.stdin)
missing = [k for k in ("viewers", "accessMode", "blocked", "remoteUnlock", "launchAtLogin", "deviceType") if k not in s]
sys.exit(f"Missing in /api/status: {missing}" if missing else 0)'

# Opening the app again must not add a second window.
open "$app"
sleep 3
[[ "$(pgrep -x TailRemoteHub | wc -l | tr -d ' ')" == 1 ]]
if [[ -n "${SCREENSHOT:-}" ]]; then screencapture -x "$SCREENSHOT" || true; fi

# Quitting the app closes the Hub too.
"$app/Contents/MacOS/TailRemote" stop
for _ in $(seq 10); do
    pgrep -x TailRemoteHub >/dev/null || { echo "The app opens and closes the Hub."; exit 0; }
    sleep 1
done
echo "The Hub kept running after the app quit." >&2
exit 1
