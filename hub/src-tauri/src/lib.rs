use qrcode::render::svg;
use qrcode::QrCode;
use serde::{Deserialize, Serialize};
use std::path::PathBuf;
use std::process::Command;
use std::time::Duration;
use tauri::{
    menu::{Menu, MenuItem},
    tray::{MouseButton, MouseButtonState, TrayIconBuilder, TrayIconEvent},
    Manager,
};

#[cfg(target_os = "windows")]
use std::os::windows::process::CommandExt;

#[cfg(target_os = "windows")]
const CREATE_NO_WINDOW: u32 = 0x0800_0000;

fn api_port() -> u16 {
    std::env::var("TAILREMOTE_PANEL_PORT")
        .ok()
        .and_then(|v| v.trim().parse::<u16>().ok())
        .filter(|&p| p >= 1024)
        .unwrap_or(17581)
}

fn candidate_local_key_paths() -> Vec<PathBuf> {
    let mut paths = Vec::new();
    if let Ok(override_path) = std::env::var("TAILREMOTE_SETTINGS_PATH") {
        let trimmed = override_path.trim();
        if !trimmed.is_empty() {
            let p = PathBuf::from(trimmed);
            if let Some(parent) = p.parent() {
                paths.push(parent.join("local.key"));
            }
        }
    }

    #[cfg(target_os = "windows")]
    {
        if let Ok(pd) = std::env::var("ProgramData") {
            paths.push(PathBuf::from(pd).join("TailRemote").join("local.key"));
        }
        if let Ok(la) = std::env::var("LOCALAPPDATA") {
            paths.push(PathBuf::from(la).join("TailRemote").join("local.key"));
        }
    }

    #[cfg(target_os = "macos")]
    {
        if let Ok(home) = std::env::var("HOME") {
            paths.push(
                PathBuf::from(home)
                    .join("Library")
                    .join("Application Support")
                    .join("TailRemote")
                    .join("local.key"),
            );
        }
    }

    #[cfg(target_os = "linux")]
    {
        if let Ok(xdg) = std::env::var("XDG_CONFIG_HOME") {
            if !xdg.trim().is_empty() {
                paths.push(PathBuf::from(xdg).join("tailremote").join("local.key"));
            }
        }
        if let Ok(home) = std::env::var("HOME") {
            paths.push(
                PathBuf::from(home)
                    .join(".config")
                    .join("tailremote")
                    .join("local.key"),
            );
        }
    }

    paths
}

fn is_valid_local_key(s: &str) -> bool {
    s.len() == 64 && s.bytes().all(|b| matches!(b, b'0'..=b'9' | b'a'..=b'f'))
}

fn read_local_key() -> Option<(String, PathBuf)> {
    for path in candidate_local_key_paths() {
        if let Ok(raw) = std::fs::read_to_string(&path) {
            let trimmed = raw.trim();
            if is_valid_local_key(trimmed) {
                return Some((trimmed.to_string(), path));
            }
        }
    }
    None
}

#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
struct EnvInfo {
    platform: &'static str,
    port: u16,
    has_local_key: bool,
    local_key_path: Option<String>,
}

#[tauri::command]
fn get_env_info() -> EnvInfo {
    let key = read_local_key();
    let platform = if cfg!(target_os = "windows") {
        "windows"
    } else if cfg!(target_os = "macos") {
        "macos"
    } else {
        "linux"
    };
    EnvInfo {
        platform,
        port: api_port(),
        has_local_key: key.is_some(),
        local_key_path: key.map(|(_, p)| p.to_string_lossy().into_owned()),
    }
}

#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
struct HostResponse {
    ok: bool,
    status: u16,
    body: String,
    discovery_complete: Option<bool>,
    error: Option<String>,
}

#[tauri::command]
async fn host_request(
    method: String,
    path: String,
    body: Option<String>,
    timeout_ms: Option<u64>,
) -> HostResponse {
    tauri::async_runtime::spawn_blocking(move || {
        if !path.starts_with('/') {
            return HostResponse {
                ok: false,
                status: 0,
                body: String::new(),
                discovery_complete: None,
                error: Some("Path must start with '/'".into()),
            };
        }

        let port = api_port();
        let origin = format!("http://127.0.0.1:{port}");
        let url = format!("{origin}{path}");
        let read_timeout = Duration::from_millis(timeout_ms.unwrap_or(6000).clamp(500, 35_000));

        let agent = ureq::AgentBuilder::new()
            .timeout_connect(Duration::from_secs(2))
            .timeout_read(read_timeout)
            .timeout_write(Duration::from_secs(3))
            .build();

        let mut req = agent.request(&method, &url).set("Origin", &origin);
        if let Some((key, _)) = read_local_key() {
            req = req.set("X-TailRemote-Local", &key);
        }

        let result = match body {
            Some(payload) if !payload.is_empty() => req
                .set("Content-Type", "application/json")
                .send_string(&payload),
            _ => req.call(),
        };

        let parse_resp = |resp: ureq::Response| {
            let status = resp.status();
            let discovery_complete = resp
                .header("X-Discovery-Complete")
                .map(|v| v.trim() != "0");
            let text = resp.into_string().unwrap_or_default();
            HostResponse {
                ok: (200..300).contains(&status),
                status,
                body: text,
                discovery_complete,
                error: None,
            }
        };

        match result {
            Ok(resp) => parse_resp(resp),
            Err(ureq::Error::Status(_, resp)) => parse_resp(resp),
            Err(ureq::Error::Transport(t)) => HostResponse {
                ok: false,
                status: 0,
                body: String::new(),
                discovery_complete: None,
                error: Some(t.to_string()),
            },
        }
    })
    .await
    .unwrap_or_else(|e| HostResponse {
        ok: false,
        status: 0,
        body: String::new(),
        discovery_complete: None,
        error: Some(e.to_string()),
    })
}

#[tauri::command]
fn render_qr_svg(text: String) -> Result<String, String> {
    if text.trim().is_empty() {
        return Err("Empty QR payload".into());
    }
    let code = QrCode::new(text.as_bytes()).map_err(|e| e.to_string())?;
    let rendered = code
        .render::<svg::Color>()
        .min_dimensions(176, 176)
        .quiet_zone(true)
        .dark_color(svg::Color("#101113"))
        .light_color(svg::Color("#f1f1f2"))
        .build();
    Ok(rendered)
}

fn find_tailscale_bin() -> Option<PathBuf> {
    #[cfg(target_os = "windows")]
    {
        for candidate in [
            r"C:\Program Files\Tailscale\tailscale.exe",
            r"C:\Program Files (x86)\Tailscale\tailscale.exe",
        ] {
            let p = PathBuf::from(candidate);
            if p.exists() {
                return Some(p);
            }
        }
        return Some(PathBuf::from("tailscale.exe"));
    }

    #[cfg(target_os = "macos")]
    {
        for candidate in [
            "/Applications/Tailscale.app/Contents/MacOS/Tailscale",
            "/opt/homebrew/bin/tailscale",
            "/usr/local/bin/tailscale",
        ] {
            let p = PathBuf::from(candidate);
            if p.exists() {
                return Some(p);
            }
        }
        return Some(PathBuf::from("tailscale"));
    }

    #[cfg(target_os = "linux")]
    {
        for candidate in ["/usr/bin/tailscale", "/usr/local/bin/tailscale"] {
            let p = PathBuf::from(candidate);
            if p.exists() {
                return Some(p);
            }
        }
        Some(PathBuf::from("tailscale"))
    }
}

fn run_hidden_command(bin: &PathBuf, args: &[&str]) -> std::io::Result<std::process::Output> {
    let mut cmd = Command::new(bin);
    cmd.args(args);
    #[cfg(target_os = "windows")]
    cmd.creation_flags(CREATE_NO_WINDOW);
    cmd.output()
}

#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
struct TailscaleProbe {
    state: String,
    auth_url: Option<String>,
}

#[derive(Deserialize)]
struct TsStatusJson {
    #[serde(rename = "BackendState")]
    backend_state: Option<String>,
    #[serde(rename = "AuthURL")]
    auth_url: Option<String>,
}

fn probe_tailscale_sync() -> TailscaleProbe {
    let Some(bin) = find_tailscale_bin() else {
        return TailscaleProbe {
            state: "missing".into(),
            auth_url: None,
        };
    };

    let output = match run_hidden_command(&bin, &["status", "--json"]) {
        Ok(o) => o,
        Err(e) if e.kind() == std::io::ErrorKind::NotFound => {
            return TailscaleProbe {
                state: "missing".into(),
                auth_url: None,
            };
        }
        Err(_) => {
            return TailscaleProbe {
                state: "unknown".into(),
                auth_url: None,
            };
        }
    };

    let stdout = String::from_utf8_lossy(&output.stdout);
    if let Ok(parsed) = serde_json::from_str::<TsStatusJson>(&stdout) {
        let raw_state = parsed.backend_state.unwrap_or_default();
        let mapped = match raw_state.as_str() {
            "Running" => "on",
            "Stopped" => "off",
            "NeedsLogin" | "NeedsMachineAuth" | "NoState" => "signin",
            "Starting" => "starting",
            _ => "unknown",
        };
        let auth_url = parsed.auth_url.filter(|u| u.starts_with("https://"));
        return TailscaleProbe {
            state: mapped.into(),
            auth_url,
        };
    }

    let stderr = String::from_utf8_lossy(&output.stderr).to_lowercase();
    if stderr.contains("stopped") || stderr.contains("not running") || stderr.contains("failed to connect") {
        TailscaleProbe {
            state: "off".into(),
            auth_url: None,
        }
    } else if stderr.contains("logged out") || stderr.contains("needs login") {
        TailscaleProbe {
            state: "signin".into(),
            auth_url: None,
        }
    } else {
        TailscaleProbe {
            state: "unknown".into(),
            auth_url: None,
        }
    }
}

#[tauri::command]
async fn tailscale_status() -> TailscaleProbe {
    tauri::async_runtime::spawn_blocking(probe_tailscale_sync)
        .await
        .unwrap_or(TailscaleProbe {
            state: "unknown".into(),
            auth_url: None,
        })
}

#[tauri::command]
async fn tailscale_turn_on() -> TailscaleProbe {
    tauri::async_runtime::spawn_blocking(|| {
        let Some(bin) = find_tailscale_bin() else {
            return TailscaleProbe {
                state: "missing".into(),
                auth_url: None,
            };
        };

        #[cfg(target_os = "windows")]
        {
            let mut sc = Command::new("sc.exe");
            sc.args(["start", "Tailscale"]);
            sc.creation_flags(CREATE_NO_WINDOW);
            let _ = sc.output();
        }

        let _ = run_hidden_command(&bin, &["up", "--timeout=8s"]);
        let probe = probe_tailscale_sync();
        if probe.state == "signin" {
            if let Some(ref url) = probe.auth_url {
                let _ = open_url_sync(url, false);
            }
        }
        probe
    })
    .await
    .unwrap_or(TailscaleProbe {
        state: "unknown".into(),
        auth_url: None,
    })
}

#[cfg(target_os = "windows")]
fn find_chromium_browser() -> Option<PathBuf> {
    let mut candidates = Vec::new();
    for env_var in ["ProgramFiles", "ProgramFiles(x86)", "LOCALAPPDATA"] {
        if let Ok(base) = std::env::var(env_var) {
            let root = PathBuf::from(base);
            candidates.push(root.join(r"Google\Chrome\Application\chrome.exe"));
            candidates.push(root.join(r"Microsoft\Edge\Application\msedge.exe"));
            candidates.push(root.join(r"BraveSoftware\Brave-Browser\Application\brave.exe"));
            candidates.push(root.join(r"Vivaldi\Application\vivaldi.exe"));
        }
    }
    candidates.into_iter().find(|p| p.exists())
}

fn open_url_sync(url: &str, app_mode: bool) -> Result<(), String> {
    if !(url.starts_with("https://") || url.starts_with("http://")) {
        return Err("Only http/https URLs are allowed".into());
    }

    #[cfg(target_os = "windows")]
    {
        if app_mode {
            if let Some(browser) = find_chromium_browser() {
                let mut cmd = Command::new(browser);
                cmd.arg(format!("--app={url}"));
                cmd.creation_flags(CREATE_NO_WINDOW);
                if cmd.spawn().is_ok() {
                    return Ok(());
                }
            }
        }
        let mut cmd = Command::new("rundll32.exe");
        cmd.args(["url.dll,FileProtocolHandler", url]);
        cmd.creation_flags(CREATE_NO_WINDOW);
        cmd.spawn().map(|_| ()).map_err(|e| e.to_string())
    }

    #[cfg(target_os = "macos")]
    {
        let _ = app_mode;
        Command::new("open")
            .arg(url)
            .spawn()
            .map(|_| ())
            .map_err(|e| e.to_string())
    }

    #[cfg(target_os = "linux")]
    {
        let _ = app_mode;
        Command::new("xdg-open")
            .arg(url)
            .spawn()
            .map(|_| ())
            .map_err(|e| e.to_string())
    }
}

#[tauri::command]
fn open_url(url: String, app_mode: Option<bool>) -> Result<(), String> {
    open_url_sync(&url, app_mode.unwrap_or(false))
}

#[tauri::command]
fn window_minimize(window: tauri::Window) {
    let _ = window.minimize();
}

#[tauri::command]
fn window_close(window: tauri::Window) {
    let _ = window.hide();
}

#[tauri::command]
fn window_quit(app: tauri::AppHandle) {
    app.exit(0);
}

#[cfg_attr(mobile, tauri::mobile_entry_point)]
pub fn run() {
    tauri::Builder::default()
        .setup(|app| {
            let open_item = MenuItem::with_id(app, "open", "Open TailRemote", true, None::<&str>)?;
            let quit_item = MenuItem::with_id(app, "quit", "Quit", true, None::<&str>)?;
            let menu = Menu::with_items(app, &[&open_item, &quit_item])?;

            let mut tray_builder = TrayIconBuilder::with_id("main-tray")
                .menu(&menu)
                .tooltip("TailRemote")
                .show_menu_on_left_click(false)
                .on_menu_event(|app, event| match event.id.as_ref() {
                    "open" => {
                        if let Some(w) = app.get_webview_window("main") {
                            let _ = w.unminimize();
                            let _ = w.show();
                            let _ = w.set_focus();
                        }
                    }
                    "quit" => {
                        app.exit(0);
                    }
                    _ => {}
                })
                .on_tray_icon_event(|tray, event| {
                    if let TrayIconEvent::Click {
                        button: MouseButton::Left,
                        button_state: MouseButtonState::Up,
                        ..
                    } = event
                    {
                        let app = tray.app_handle();
                        if let Some(w) = app.get_webview_window("main") {
                            let _ = w.unminimize();
                            let _ = w.show();
                            let _ = w.set_focus();
                        }
                    }
                });

            if let Some(icon) = app.default_window_icon() {
                tray_builder = tray_builder.icon(icon.clone());
            }
            let _ = tray_builder.build(app)?;
            Ok(())
        })
        .invoke_handler(tauri::generate_handler![
            get_env_info,
            host_request,
            render_qr_svg,
            tailscale_status,
            tailscale_turn_on,
            open_url,
            window_minimize,
            window_close,
            window_quit,
        ])
        .run(tauri::generate_context!())
        .expect("error while running TailRemote Hub");
}
