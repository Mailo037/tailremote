# TailRemote Hub (Tauri v2)

Cross-platform desktop Hub UI for TailRemote (Windows, macOS, Linux) built with **Tauri v2** + zero-dependency vanilla HTML/CSS/ES Modules.

## Architecture

- **[ui/](ui/)** — Single shared UI codebase following [DESIGN.md](../DESIGN.md) tokens, including Tailscale & LAN/VPN sharing, QR codes, device management, custom icons, and viewer access. A sidebar switches between Share, Devices, Access, Notifications, and Settings. Device versions and update actions are shown in Devices. The local app update is in Settings → About.
  - `ui/alert.html` and `ui/alert.js`: the small window for approval prompts of other PCs.
  - `ui/tooltip.js` shows every `title` as our own tooltip (the same file as `web/tooltip.js`). `ui/secret.js` blurs addresses and QR codes until they are pressed.
  - `ui/row-drag.js` lets the paths of a device trade places.
  - `ui/device-map.js` draws the map on the Devices page. `ui/map-layout.js` places everything so that nothing covers anything else. `ui/paths.js` holds the rules: which addresses of a device are in the same network, and which path a connection takes.
  - `ui/window-icon.js` adds the chosen name and icon of a device to the address of its viewer window, for the title and the taskbar.
  - `ui/versions.js` holds the version rules used by the Devices list: which device has an update, and what its update is doing.
  - `ui/i18n/` holds one pack per language. Every pack needs the same keys; `tests/hub-ui.test.mjs` checks this. Write "PC" for the computer the Hub runs on: on macOS it is shown as "Mac".
- **[src-tauri/](src-tauri/)** — Thin cross-platform Rust bridge that reads the host `local.key`, proxies requests to the local host, renders crisp SVG QR codes, probes Tailscale status, opens peer sessions, and shows a tray icon when no host is installed next to it.
  - `src/alerts.rs`: waits for approval prompts of other PCs and opens the window for them.
  - `src/paths.rs`: measures how long a device takes to answer, through Tailscale and in the local network.
  - `src/keys.rs` (Windows): gives Alt+Tab, the Windows key and the like to the viewer window in front. It runs as its own process (`tailremote-hub viewer-keys`), started with every viewer window, and ends when none has been open for two minutes. The page asks for the keys with an invisible mark in its title (`markTitle` in `web/window-identity.js`).
  - `src/peer.rs`: asks other devices for their version and updates them. It uses the system's `curl` and only accepts HTTPS addresses.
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

On Windows, `POST /api/settings` also takes `{"autoUpdate": bool}`. `GET /api/status` reports `autoUpdate`, and `autoUpdateSilent` when an update needs no approval from Windows. The Hub shows the switch only for hosts that report it.

## Paths to other devices

Connections use Tailscale unless the user prefers the local network for a device on the map. The Hub then opens `http://<ip>:<port>/` of its Direct Network, and the viewer asks for the passcode the first time. The address comes from the device's `/api/status`, and only counts if both computers report the same subnet. Before every connection the Hub checks that the address answers, and uses Tailscale if it does not. The choice is stored per device on this computer.

The map also links two other devices that share a network this computer is not in. Many routers use the same subnet, so they must also be behind the same public address (`CurAddr` in `tailscale status --json`, a /64 for IPv6). There is no link while Tailscale has only reached one of them through a relay.

This computer cannot measure between two others, so the Hub asks one of them for `GET /api/paths`, which every device of the tailnet may read. It answers `{"paths": [{"dns", "tailscale", "lan", "direct", "preferred"}]}` with times in ms for each computer of the tailnet that is online. A path that does not answer is missing, `direct` says that TailRemote itself answers over LAN, and `preferred` is `lan` or `tailscale`. The host only measures when it is asked, at most every four seconds, and whoever asks cannot choose the targets (`windows/host/PeerPaths.cpp`). The Hub tells its own host which devices use LAN with `POST /api/settings {"lanPeers": ["<dns>"]}`. Only Windows hosts have this. Without it the lines have no times, and none of them stands out.

### Computers without Tailscale

A host with Direct Network on, but without Tailscale, announces `_tailremote._tcp` with its address in the local network. Every Windows host listens for that when it is asked for `/api/paths`, and adds `"nearby": [{"id", "name", "os", "lan"}]`. The address itself only goes to the Hub of the same computer, as `url`. Only addresses in a network of that host count.

The Hub opens such a computer as `https://<host in between>:7443/via/<id>`. The page comes from the host in between, and its requests go to `/api/via/<id>/...`, which `windows/host/HostRelay.cpp` sends on as `/api/...`:

- The viewer needs full control of the host in between. Whoever has that could open the other computer there anyway, so this opens nothing new.
- The other computer still asks for its passcode. Its cookie is kept as `tr_via`, only for this path, and the viewer has a key of its own for each of the two (`X-TailRemote-Viewer` and `X-TailRemote-Via`).
- Answers of the other computer have the header `X-TailRemote-Relayed`, so the page can tell who refused it.
- In the answer to an offer, the host puts a UDP port of its own Tailscale address in place of the other computer's. `UdpRelays` in `windows/host/Relay.cpp` passes the packets on without reading them, only for this viewer, and stops when its access ends. DTLS stays between the browser and the other computer.

With **Automatic**, `autoPath` in `ui/paths.js` picks the path from the last six measurements: fewer missed answers first, then the shorter time. LAN has to be at least 3 ms and a quarter faster, because Tailscale does not encrypt it.

## Approval prompts of other PCs

A Windows host lets chosen devices answer its approval prompts (UAC) without a session. Both sides have to agree:

- **The PC that asks** stores the Tailscale ids of these devices: `POST /api/settings {"uacPeers": ["<peer id>"]}`, reported back in `/api/status`. The list is separate from viewer access, and it is empty by default. A blocked device is always refused. `/api/peers` only lists computers, so `/api/status` also has `uacPhones` for the Hub: the Android devices of the tailnet as `{"id", "name", "dns"}`, and the phones that used the LAN / VPN passcode as `{"id": "lan:<fingerprint>", "name", "lan": true}`.
- **The device that answers** turns on notifications. The Hub then keeps running without a window, starts at login with `--background`, and stores the setting in `alerts.json` in its config folder. The Android app asks while its device list is open. In the background a service (`PromptService`) waits, but only for the PCs turned on under Requests.

| Route | Answer |
| --- | --- |
| `GET /api/uac?seen=<revision>` | Waits up to 25 seconds for a change, or as long as `hold=<seconds>` says (at most 120). `{"revision", "id", "prompt": "none" \| "confirm" \| "credentials" \| "unreachable", "image": "<base64 JPEG>"}` |
| `POST /api/uac` | `{"id", "allow": bool, "code"}`. The host types the reply only into the prompt with this id. |

A prompt that is still open after a reply gets a new revision with the same id. The Hub then says that Windows is still asking. Both routes exist only on the Tailscale address, because the LAN / VPN address has no encryption of its own.

There the Android app uses `POST /api/link/hello` and `POST /api/link`, which encrypt every request and answer (`windows/host/HostLink.h` describes how, `android/src/com/tailremote/viewer/HostLink.java` is the other side). The app gets the fingerprint of the PC's key from the QR code: `HTTP://<ip>:<port>/T/<passcode>.<fingerprint>`. The PC knows a phone by the fingerprint of the phone's key, which is its id in `uacPeers`. Every request also needs the current passcode. Only Windows hosts have these routes.

## Phones that share their screen

While an Android phone shares its screen, it tells every saved Windows PC so every 25 seconds: with the action `share` through `POST /api/link`, or with `POST /api/phone/share` through Tailscale. Both carry `{"port", "code"}`, and port `0` ends it. The PC takes the address from the connection, keeps the phone only in memory, and forgets it after 75 seconds of silence. `/api/status` then has `sharedPhones` as `{"id", "name", "lan", "url"}`, only for the Hub, which lists the phone with **Connect**. Other phones that use the encrypted link get the same list as `phones` in their `status` answer.

### Asking a phone for its screen

**Connect** at a phone that does not share its screen yet asks the phone first. The Hub polls until the phone agrees and then opens the viewer. All numbers are strings.

| Route | Who | Answer |
| --- | --- | --- |
| `POST /api/phone/ask` `{"id"}` | Hub | `{"ask": "<number>"}`. A new question replaces the older one. `{"cancel": "<number>"}` ends it. |
| `GET /api/phone/ask?ask=<number>` | Hub | `{"state": "waiting" \| "seen" \| "declined" \| "sharing" \| "gone", "url"}`. `seen` means that the phone got the question, `url` comes with `sharing`. |
| `GET /api/phone/asks?seen=<number>&hold=<seconds>` | Phone, Tailscale | Waits for a change. `{"ask": "<number>"}`, empty without a question. In the local network: action `asks`. |
| `POST /api/phone/decline` `{"ask"}` | Phone, Tailscale | In the local network: action `decline`. |

A question ends after two minutes and is only kept in memory. The phone needs no consent in the Hub for this, because it only shows its own screen. While the app is open, it brings up Android's question at once (`ShareAsks.java`). In the background `PromptService` shows a notification, if **Show this phone** or the notifications for this PC are on. Android always asks before it hands out the screen, so there is no connection without a tap on the phone.

## Updating other devices

The Devices list reads `/api/status` of every device that is online and shows its version and update action in the same row. To update one, the Hub asks for access like a viewer does, so the device needs to give this PC full control. If the device is set to **Ask first**, someone has to allow it there once.

## Turning other devices off and on

The device menu offers Sleep and Shut down when the device lists them in the `power` array of its `/api/status`. Before sending a power action, the Hub checks whether this PC or a live TailRemote PC in the target LAN can wake it. If none is found, it shows a warning. It then asks for access as above and sends `POST /api/power` with `{"action": "sleep" | "shutdown", "force": false}`. Windows answers `409` with the code `force-needed` when someone else is signed in; the next Shut down sends `force`. Code: `windows/host/Power.cpp`, `linux/src/host/tr_host_power.c`, `macos/Sources/TailRemote/HostControllerPower.swift`.

Waking goes through the local host, which knows the network cards of every device it has seen online. If this computer is in another network, it asks an online device there to send the packet, and that device must give this computer full control.

## Information about a device

The Info page of the Android app uses these routes. Like Sleep and Shut down, they need full control. A phone in the local network sends the actions `system`, `awake`, and `tailscale` through `POST /api/link` instead, and `system` then only needs the passcode.

| Route | Answer |
| --- | --- |
| `GET /api/system` | `os`, `uptime` in seconds, `cpu`, `memory`, `disks`, `battery`, `tailscale`, and `awake`. Sizes are in bytes. Values the system does not know are missing. |
| `POST /api/awake` | `{"on": bool}` keeps the computer from going to sleep by itself. The host stores it and applies it again after a restart. |
| `POST /api/tailscale/update` | Starts the update of Tailscale and answers at once. Afterwards `tailscale` in `/api/system` reports `updating`, `updateFailed`, or the new `version`. On macOS `canUpdate` is `false`. |

Code: `windows/host/SystemInfo.cpp`, `linux/src/host/tr_host_info.c`, `macos/Sources/TailRemote/HostControllerSystem.swift`.

## Command line

`tailremote devices`, `info`, `connect`, `ssh`, and `update` run in the Hub (`src/cli.rs`), so there is one version for all systems. Each host starts `tailremote-hub cli <command>` and passes on its input, output, and exit code. No window opens and the "only one Hub" rule does not apply. To add a command, extend `cli.rs` and the short lists in `windows/host/cli/CliService.cpp`, `linux/src/tr_hub.c`, and `macos/Sources/TailRemote/CLI.swift`.

The device list comes from `tailscale status`, and the rest from the public `/api/status` of each device. Links with an access token are never part of the output. For each update of another device the command asks for access with a new viewer key, which it does not store.

## Remote viewers and the Hub window

Remote viewers must not be able to click or type in the Hub. On Windows and macOS the host blocks this, on macOS by the Hub's bundle id `com.tailremote.hub`. On Linux the host marks each injected press in `$XDG_RUNTIME_DIR/tailremote-remote-input`, and the Hub drops presses that arrive within 500 ms of a mark. GTK repeats held keys by itself, so a dropped key stays dropped until it is released.

## macOS app

`macos/build.sh` builds the Hub, puts it at `TailRemote.app/Contents/Helpers/TailRemoteHub.app`, and signs it before the app. The app opens it as its window, and closes it on quit. If the Hub is missing or not running one second after the start, the app shows an error; the menu bar and sharing keep working.

## Linux packages

The Hub is installed as `/usr/lib/tailremote/tailremote-hub`. `tailremote` and `tailremote panel` open it. If it is missing, or quits with an error within 1.5 seconds, they print why and exit with code 1. Without a terminal, such as from the app menu, a notification shows the message too.

## Run & Build

Requires Rust (`cargo`). No npm build step or bundler is needed.

```powershell
# Development run
cargo run --manifest-path hub/src-tauri/Cargo.toml

# Release binary
cargo build --release --manifest-path hub/src-tauri/Cargo.toml
```

Output binary on Windows: `hub/src-tauri/target/release/tailremote-hub.exe`.
