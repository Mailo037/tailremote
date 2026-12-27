# Build, test and release

How to build TailRemote from source, test it, and publish it. What the app does is in [README.md](README.md), the look in [DESIGN.md](DESIGN.md), and the rules for agents in [AGENTS.md](AGENTS.md).

## Project structure

| Folder | What is in it |
| :--- | :--- |
| `web/` | The viewer that every host serves to the browser. No packages needed at runtime. |
| `hub/` | The desktop window for Windows, macOS and Linux (Tauri). See [hub/README.md](hub/README.md). |
| `windows/`, `macos/`, `linux/` | The hosts that share the screen. See [windows/README.md](windows/README.md) and [linux/README.md](linux/README.md). |
| `android/` | The Android app. |
| `tailrtc/` | The connection for picture, sound and input, in C. See [tailrtc/README.md](tailrtc/README.md). |
| `shared/` | Code that several hosts use. |
| `scripts/` | Helpers for minifying, the changelog and releases. |
| `tests/` | Tests for all parts. |

---

## Build from Source

### macOS
Requires Xcode Command Line Tools (Swift 5.10+) and Rust on Apple Silicon (macOS 13.0+). Rust builds the Hub, which is the app's window.

```sh
./macos/install.sh
open ~/Applications/TailRemote.app
```

This builds `TailRemote.app`, installs it to `~/Applications/TailRemote.app`, and symlinks the CLI to `/opt/homebrew/bin/tailremote`.

Settings are persisted in `~/Library/Application Support/TailRemote/settings.json`.

### Windows
Requires CMake 3.24+ and Visual Studio 2022 Build Tools. See [windows/README.md](windows/README.md) for full Windows setup and build instructions:

```powershell
.\windows\build.ps1 -Architecture x64
```

### Omarchy / Arch Linux
Requires CMake, Ninja, GCC, `wayland`, `wayland-protocols`, `libpipewire`, `wl-clipboard`, and `curl`:

```sh
./tailrtc/scripts/build_mbedtls_min.sh
cmake -S linux -B linux/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build linux/build
ctest --test-dir linux/build --output-on-failure
```

See [linux/README.md](linux/README.md) for the Hub window and the `.deb` package.

### Android
Requires JDK 11 or newer and the Android SDK with build tools, a platform, the NDK and CMake. `ANDROID_HOME` must point to the SDK:

```sh
bash android/build.sh
```

On Windows, use `android\build.ps1`. The result is `android/dist/TailRemote-android.apk`. `tests/android/emulator_test.py` runs it in a booted emulator that allows `adb root`, against a pretend PC. CI does the same for every change in `android/` or `tailrtc/`; `gh workflow run ci-checks.yml -f only=android` runs only this part.

The NDK builds `android/native/` into `libtailremote.so`: `tailrtc/` with a small Mbed TLS, for arm64, 32-bit ARM and x86_64. The first build downloads Mbed TLS and checks its checksum. The results stay in `android/.native/`, so later builds are faster. The APK also contains `web/`, because a phone that shares its screen hands out the viewer page itself.

### Slim WebRTC Source Build (macOS Benchmark / Receiver Harness Only)
Production macOS, Windows, and Linux builds use the in-tree C `tailrtc/` engine. If you want to run the macOS head-to-head `MediaTransport` benchmark against libwebrtc M158 as a reference receiver:

```sh
# macOS: build slim WebRTC.xcframework for the reference receiver / benchmark harness
./scripts/webrtc/build-macos.sh
TAILREMOTE_WEBRTC_LOCAL_PATH=/path/to/WebRTC.xcframework swift test --package-path macos
```

---

## Release checksums

Each release has one `SHA256SUMS.txt` for all uploaded files, including any downloads without a version in their name. The automatic release updates the list when it adds macOS files and refreshes `latest.json`.

Run `sha256sum --check --ignore-missing SHA256SUMS.txt` in the folder with your downloads to check the files you have.

## Packaging & Notarization (macOS Release)

To build a signed `.dmg` and `.zip` for distribution (requires a `Developer ID Application` certificate):

```sh
# One-time setup for Apple notarization credentials
xcrun notarytool store-credentials tailremote \
  --apple-id <your-apple-id> \
  --team-id <YOUR_TEAM_ID> \
  --password <app-specific-password>

# Build, sign with hardened runtime, notarize, and staple
NOTARY_PROFILE=tailremote ./macos/release.sh
```

Output artifacts are written to `macos/dist/`.

---

## Tests

Run these before you commit. CI runs them too (`.github/workflows/ci-checks.yml`), but only for the parts that changed.

```sh
node --test tests/*.test.mjs             # Logic of the viewer, the Hub and the Android app
python scripts/minify-web.py --check     # Minified viewer and version of the translations
python tests/web_smoke.py                # The viewer in a headless Chrome
cargo test --manifest-path hub/src-tauri/Cargo.toml
```

`tests/android/emulator_test.py` is described under [Android](#android), the Windows tests in [tests/windows/README.md](tests/windows/README.md).

## Publish a release

1. Raise the version in `windows/CMakeLists.txt` (two places), `hub/package.json`, `hub/src-tauri/Cargo.toml`, `hub/src-tauri/Cargo.lock`, `hub/src-tauri/tauri.conf.json` and `android/assets/launcher.js`.
2. Add a section for it at the top of [CHANGELOG.md](CHANGELOG.md). It becomes the text of the release.
3. Push to `main`. `.github/workflows/fork-release.yml` builds everything and creates the tag. Never push the tag yourself, because an existing tag stops the release.

The macOS files are added a little later, because Mac runners are not always free. The release does not wait for the CI checks.

---

## End-to-End Tests

The connected web viewer enables remote control, clipboard sync, and file transfers by default. The Permissions card in the viewer toolbar lets a user turn each one off for the current host. These choices stay in that browser's local storage.

With a virtual display active on macOS, run the visual input fixture on the host:

```sh
swift tests/e2e/input-fixture.swift
```

On the viewer machine (Chrome + Node.js 22+):

```sh
HEADED=1 node tests/e2e/viewer.mjs "$HOST_URL/display/virtual" --fixture
```
