# TailRemote Hub (Tauri v2)

Cross-platform desktop Hub UI for TailRemote (Windows, macOS, Linux) built with **Tauri v2** + zero-dependency vanilla HTML/CSS/ES Modules.

## Architecture

- **[ui/](ui/)** — Single shared UI codebase following [DESIGN.md](../DESIGN.md) tokens, including Tailscale & LAN/VPN sharing, QR codes, device management, custom icons, updates, and the full **Viewer Access** (`Zugriff`) page.
  - `ui/i18n/` holds one pack per language. Every pack needs the same keys; `tests/hub-ui.test.mjs` checks this. Write "PC" for the computer the Hub runs on: on macOS it is shown as "Mac".
- **[src-tauri/](src-tauri/)** — Thin cross-platform Rust bridge that reads the host `local.key`, proxies requests to the local host, renders crisp SVG QR codes, probes Tailscale status, opens peer sessions, and shows a tray icon when no host is installed next to it.
  - `src/unix.rs`: one Hub at a time on macOS and Linux. A second launch raises the first window.
  - `src/linux.rs`: remote-input guard, finding and waking devices without a running host (`tailremote peers`, `tailremote wake`), autostart through the `tailremote-host.service` user unit, viewer app windows, AI helper.
  - `src/macos.rs`: finds and starts the app the Hub ships in, viewer app windows.
  - `tauri.macos.conf.json` replaces the window settings on macOS to get the native window buttons.

## Host connection

The Hub talks to `127.0.0.1:17581`, or `7442` on Linux. Set `TAILREMOTE_PANEL_PORT` when the host uses another port.

On macOS only the host app can change its login item, Remote Unlock, and privacy permissions, so the Hub asks it through local-only routes. Hosts without these routes answer with an error, which the Hub shows.

| Route | Body |
| --- | --- |
| `POST /api/settings` | `{"launchAtLogin": bool}` or `{"remoteUnlock": bool}`; answers `needsApproval: true` if the user must allow it in System Settings |
| `POST /api/permissions` | `{"request": "screen"}` or `{"request": "control"}` |
| `POST /api/peers/open` | `{"id": "<peer id>", "name": "<device name>"}`; raises an open viewer window or opens a new one |

## Remote viewers and the Hub window

Remote viewers must not be able to click or type in the Hub. On Windows and macOS the host blocks this, on macOS by the Hub's bundle id `com.tailremote.hub`. On Linux the host marks each injected press in `$XDG_RUNTIME_DIR/tailremote-remote-input`, and the Hub drops presses that arrive within 500 ms of a mark. GTK repeats held keys by itself, so a dropped key stays dropped until it is released.

## macOS app

`macos/build.sh` builds the Hub, puts it at `TailRemote.app/Contents/Helpers/TailRemoteHub.app`, and signs it before the app. The app opens it as its window, closes it on quit, and falls back to the built-in window if it is missing or not running one second after the start. `TAILREMOTE_SKIP_HUB=1` builds the app without it.

## Linux packages

The Hub is installed as `/usr/lib/tailremote/tailremote-hub`. `tailremote` and `tailremote panel` open it, and fall back to the host's built-in window if it is missing or quits with an error within 1.5 seconds. `tailremote panel --native` always opens the built-in window.

## Run & Build

Requires Rust (`cargo`). No npm build step or bundler is needed.

```powershell
# Development run
cargo run --manifest-path hub/src-tauri/Cargo.toml

# Release binary
cargo build --release --manifest-path hub/src-tauri/Cargo.toml
```

Output binary on Windows: `hub/src-tauri/target/release/tailremote-hub.exe`.
