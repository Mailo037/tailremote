# TailRemote Agent Guidelines

## Project Overview

TailRemote is an unofficial fork of LewisOrton/tailremote: a lightweight native remote desktop host for macOS, Windows, and Linux (Wayland) paired with a zero-dependency vanilla ES module web viewer in `web/`.

- **Visual Design System**: See [DESIGN.md](DESIGN.md), and [docs/ICONS.md](docs/ICONS.md) before you draw an icon. Always follow its token palette, corner radii, icon treatment, motion rules, and anti-clutter rules when editing `web/`.
- **Build, Packaging, Testing & Releases**: See [BUILD.md](BUILD.md).
- **Where docs go**: [README.md](README.md) is only for end users: what the app does and how to install and use it. Build steps, tests and architecture go to `BUILD.md` or the README of the folder. When behaviour, settings or commands change, update the docs in the same change, including the translations in `docs/i18n/`.

## Web Viewer Architecture (`web/`)

Keep the web viewer zero-dependency (no runtime CDN assets, no npm runtime bundles) and modular:

- `web/style.css` — Single source of design tokens and styles. Use tokens (`--bg`, `--s1`..`--s3`, `--t1`..`--t4`, `--accent`, `--danger`, `--radius`, `--inner`, `--radius-sm`), never hardcode one-off colours or extra radii.
- `web/toolbar-dock.js` — Movable and dockable toolbar positioning, snap targets, persistence, `#revealBar` syncing, and dynamic `#panel` anchoring.
- `web/ui-controls.js` — Shared base UI primitives: custom select dropdown (synced with a visually hidden native `<select>` for accessibility and smoke tests), right-click / mobile long-press context menu, and scroll-edge fade observer.
- `web/panels.js`, `web/panel-stream.js`, `web/display-mode.js`, `web/display-switcher.js` — Display, stream, and host update panels built on the shared controls.
- `web/tooltip.js` — Shows every `title` as our own tooltip. `hub/ui/tooltip.js` is the same file, so change both together.
- `web/window-identity.js` — Window title and taskbar icon of the device. The Hub sends both in the address fragment (`hub/ui/window-icon.js`), so change both together. The mark in the title that asks for Alt+Tab and the Windows key belongs to `hub/src-tauri/src/keys.rs`.
- `web/overlay.js`, `web/i18n.js` — Connection/auth overlay, HUD stats, and localization packs (`web/i18n/*.json`).

## Desktop Hub (`hub/`)

- The TailRemote window on Windows, macOS, and Linux: one Tauri app with shared pages in `hub/ui/`. See [hub/README.md](hub/README.md).
- macOS and Linux have no other window. If the Hub is missing or does not start, the host shows an error.
- Every `.deb`, Arch package, and `TailRemote.app` must contain the Hub.

## Android Viewer App (`android/`)

- Lightweight native Android WebView shell (`android/src/com/tailremote/viewer/MainActivity.java`) paired with a Variant C host launcher in `android/assets/`.
- Built directly with Android SDK `aapt2`, `javac`, `d8`, `zipalign`, and `apksigner`, plus the NDK and CMake for `android/native/`, via `android/build.ps1` (Windows) or `android/build.sh` (Linux/macOS), outputting `android/dist/TailRemote-android.apk`.
- `android/assets/launcher.js` holds the shell and the device list, `prompts.js` the Requests screen, `updates.js` the logic for versions and updates, `power.js` the logic for turning PCs off and waking them (`WakePacket.java` sends the packet), `info.js` the Info page of a PC, `tailnet.js` which PCs need Tailscale on the phone, `gestures.js` swiping between screens and pulling down to refresh. `AppLanguage.java` gives notifications the language chosen in the app. `PromptWatcher.java` follows the approval prompts, `PromptService.java` shows them as notifications. `HostLink.java` encrypts requests to Windows PCs in the local network; its other side is `windows/host/HostLink.cpp`, so change both together.
- Sharing the phone's screen (beta, view only): `ScreenShareService.java` answers the viewer page and owns the viewer, `ShareAnnouncer.java` tells the saved PCs so that they list the phone, `ShareAsks.java` waits for a PC that wants to see the screen, `ShareServer.java` is its web server, `ShareAccess.java` the code, `ShareNetwork.java` the allowed addresses, `ScreenEncoder.java` the picture, and `RtcSession.java` with `android/native/` the connection through `tailrtc/`. `share.js` is the card in Settings. The requests are the same as those of a PC in LAN / VPN mode.

## UI & Consistency Rules

- **English by default** in code, docs, and `EN_DICT` in `web/i18n.js`. Keep all 8 locale packs in `web/i18n/` in sync and update `I18N_VERSION` whenever a locale pack changes.
- **No native dropdowns or context menus** on app chrome; use `enhanceSelect()` and `attachContextMenu()` from `web/ui-controls.js`.
- **Smooth transitions**: Fade/slide panels, blur-fade icon state swaps, and respect `prefers-reduced-motion: reduce`.
- **Destructive actions are red** (`--danger`), separated from safe actions.

## Verification Checklist

Run these checks before committing web viewer changes:

1. `node --test tests/*.test.mjs` — JavaScript unit tests.
2. `python scripts/minify-web.py --check` — Validates JS/CSS/HTML minification, `calc()` spacing, `modulepreload` entries, and `I18N_VERSION` hash.
3. `python tests/web_smoke.py` — End-to-end headless Chrome smoke test against the minified web bundle.

## Releases

- `.github/workflows/fork-release.yml` runs on every push to `main`, but publishes only when `TAILREMOTE_VERSION` in `windows/CMakeLists.txt` has no tag yet.
- To release: raise the version everywhere it is set, add the changelog section, and push to `main`. Never push the tag yourself: the workflow creates it, and an existing tag stops the release.
- Do not change the version in normal work.
