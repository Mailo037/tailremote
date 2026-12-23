# TailRemote Hub (Tauri v2)

Cross-platform desktop Hub UI for TailRemote (Windows, macOS, Linux) built with **Tauri v2** + zero-dependency vanilla HTML/CSS/ES Modules.

## Architecture

- **[ui/](ui/)** — Single shared UI codebase following [DESIGN.md](../DESIGN.md) tokens, including Tailscale & LAN/VPN sharing, QR codes, device management, custom icons, updates, and the full **Viewer Access** (`Zugriff`) page.
- **[src-tauri/](src-tauri/)** — Thin cross-platform Rust bridge that reads the host `local.key`, proxies requests to `http://127.0.0.1:17581`, renders crisp SVG QR codes, probes Tailscale status, opens peer sessions, and provides the system tray.

## Run & Build

Requires Rust (`cargo`). No npm build step or bundler is needed.

```powershell
# Development run
cargo run --manifest-path hub/src-tauri/Cargo.toml

# Release binary
cargo build --release --manifest-path hub/src-tauri/Cargo.toml
```

Output binary on Windows: `hub/src-tauri/target/release/tailremote-hub.exe`.
