mod alerts;
mod cli;
#[cfg(target_os = "windows")]
mod keys;
#[cfg(target_os = "linux")]
mod linux;
#[cfg(target_os = "macos")]
mod macos;
mod paths;
mod peer;
#[cfg(unix)]
mod unix;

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

/// Port the host listens on unless `TAILREMOTE_PANEL_PORT` names another one.
const DEFAULT_API_PORT: u16 = if cfg!(target_os = "linux") { 7442 } else { 17581 };

fn api_port() -> u16 {
    std::env::var("TAILREMOTE_PANEL_PORT")
        .ok()
        .and_then(|v| v.trim().parse::<u16>().ok())
        .filter(|&p| p >= 1024)
        .unwrap_or(DEFAULT_API_PORT)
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

/// Asks the local host and waits for the answer.
fn host_request_sync(method: &str, path: &str, body: Option<&str>, timeout_ms: u64) -> HostResponse {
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
    let read_timeout = Duration::from_millis(timeout_ms.clamp(500, 35_000));

    let agent = ureq::AgentBuilder::new()
        .timeout_connect(Duration::from_secs(2))
        .timeout_read(read_timeout)
        .timeout_write(Duration::from_secs(3))
        .build();

    let mut req = agent.request(method, &url).set("Origin", &origin);
    if let Some((key, _)) = read_local_key() {
        req = req.set("X-TailRemote-Local", &key);
    }

    let result = match body {
        Some(payload) if !payload.is_empty() => req
            .set("Content-Type", "application/json")
            .send_string(payload),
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
}

#[tauri::command]
async fn host_request(
    method: String,
    path: String,
    body: Option<String>,
    timeout_ms: Option<u64>,
) -> HostResponse {
    tauri::async_runtime::spawn_blocking(move || {
        host_request_sync(&method, &path, body.as_deref(), timeout_ms.unwrap_or(6000))
    })
    .await
    .unwrap_or_else(|e| peer::failure(e.to_string()))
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
    // The app's own binary doubles as the command line tool, but may open its window instead.
    #[cfg(target_os = "macos")]
    cmd.env("TAILSCALE_BE_CLI", "1");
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

        #[cfg(target_os = "macos")]
        if matches!(probe_tailscale_sync().state.as_str(), "off" | "unknown")
            && macos::start_tailscale_app()
        {
            std::thread::sleep(Duration::from_millis(1500));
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

/// Starts a program that outlives this one. It must not hold on to the output of `tailremote connect`.
#[cfg(target_os = "windows")]
fn spawn_quiet(cmd: &mut Command) -> std::io::Result<()> {
    use std::process::Stdio;
    cmd.creation_flags(CREATE_NO_WINDOW).stdin(Stdio::null()).stdout(Stdio::null()).stderr(Stdio::null());
    cmd.spawn().map(|_| ())
}

fn open_url_sync(url: &str, app_mode: bool) -> Result<(), String> {
    if !(url.starts_with("https://") || url.starts_with("http://")) {
        return Err("Only http/https URLs are allowed".into());
    }
    // A viewer address can carry the window icon in its fragment. That is too long for the system's
    // URL handler, and an ordinary browser tab works without it.
    let fallback = if app_mode { url.split('#').next().unwrap_or(url) } else { url };

    #[cfg(target_os = "windows")]
    {
        if app_mode {
            if let Some(browser) = find_chromium_browser() {
                let mut cmd = Command::new(browser);
                cmd.arg(format!("--app={url}"));
                if spawn_quiet(&mut cmd).is_ok() {
                    keys::start();
                    return Ok(());
                }
            }
        }
        let mut cmd = Command::new("rundll32.exe");
        cmd.args(["url.dll,FileProtocolHandler", fallback]);
        spawn_quiet(&mut cmd).map_err(|e| e.to_string())
    }

    #[cfg(unix)]
    {
        #[cfg(target_os = "linux")]
        use linux::open_app_window;
        #[cfg(target_os = "macos")]
        use macos::open_app_window;

        if app_mode && open_app_window(url) {
            return Ok(());
        }
        let opener = if cfg!(target_os = "macos") { "/usr/bin/open" } else { "xdg-open" };
        unix::spawn_detached(Command::new(opener).arg(fallback))
    }
}

#[tauri::command]
async fn open_url(url: String, app_mode: Option<bool>) -> Result<(), String> {
    tauri::async_runtime::spawn_blocking(move || open_url_sync(&url, app_mode.unwrap_or(false)))
        .await
        .map_err(|e| e.to_string())?
}

/// Opens a terminal with the installed AI command line tool and the given prompt.
#[tauri::command]
fn open_ai_cli(prompt: String) -> Result<(), String> {
    #[cfg(target_os = "linux")]
    return linux::open_ai_cli(&prompt);

    #[cfg(not(target_os = "linux"))]
    {
        let _ = prompt;
        Err("Only available on Linux".into())
    }
}

#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
struct LocalSystemState {
    host_installed: bool,
    host_web_ok: bool,
    host_path: Option<String>,
    launch_at_login: bool,
    remote_unlock: bool,
    ai_cli: Option<&'static str>,
    app_version: &'static str,
}

fn check_host_web_ok(host: &PathBuf) -> bool {
    #[cfg(target_os = "windows")]
    {
        if let Some(dir) = host.parent() {
            return dir.join("Web").join("index.html").exists();
        }
        return false;
    }
    #[cfg(not(target_os = "windows"))]
    {
        let _ = host;
        true
    }
}

#[cfg(target_os = "windows")]
fn run_elevated_exact(exe: &PathBuf, params: &str) -> Result<u32, String> {
    use std::ffi::OsStr;
    use std::os::windows::ffi::OsStrExt;
    use std::ptr;

    #[repr(C)]
    #[allow(non_snake_case)]
    struct SHELLEXECUTEINFOW {
        cbSize: u32,
        fMask: u32,
        hwnd: *mut std::ffi::c_void,
        lpVerb: *const u16,
        lpFile: *const u16,
        lpParameters: *const u16,
        lpDirectory: *const u16,
        nShow: i32,
        hInstApp: *mut std::ffi::c_void,
        lpIDList: *mut std::ffi::c_void,
        lpClass: *const u16,
        hkeyClass: *mut std::ffi::c_void,
        dwHotKey: u32,
        hIconOrMonitor: *mut std::ffi::c_void,
        hProcess: *mut std::ffi::c_void,
    }

    #[link(name = "shell32")]
    extern "system" {
        fn ShellExecuteExW(pExecInfo: *mut SHELLEXECUTEINFOW) -> i32;
    }
    #[link(name = "kernel32")]
    extern "system" {
        fn WaitForSingleObject(hHandle: *mut std::ffi::c_void, dwMilliseconds: u32) -> u32;
        fn GetExitCodeProcess(hProcess: *mut std::ffi::c_void, lpExitCode: *mut u32) -> i32;
        fn CloseHandle(hObject: *mut std::ffi::c_void) -> i32;
    }

    fn to_wide(s: &OsStr) -> Vec<u16> {
        s.encode_wide().chain(std::iter::once(0)).collect()
    }

    let verb = to_wide(OsStr::new("runas"));
    let file = to_wide(exe.as_os_str());
    let args = to_wide(OsStr::new(params));
    let dir = exe.parent().map(|p| to_wide(p.as_os_str()));

    let mut sei = SHELLEXECUTEINFOW {
        cbSize: std::mem::size_of::<SHELLEXECUTEINFOW>() as u32,
        fMask: 0x0000_0040, // SEE_MASK_NOCLOSEPROCESS
        hwnd: ptr::null_mut(),
        lpVerb: verb.as_ptr(),
        lpFile: file.as_ptr(),
        lpParameters: args.as_ptr(),
        lpDirectory: dir.as_ref().map_or(ptr::null(), |d| d.as_ptr()),
        nShow: 0, // SW_HIDE
        hInstApp: ptr::null_mut(),
        lpIDList: ptr::null_mut(),
        lpClass: ptr::null(),
        hkeyClass: ptr::null_mut(),
        dwHotKey: 0,
        hIconOrMonitor: ptr::null_mut(),
        hProcess: ptr::null_mut(),
    };

    let ok = unsafe { ShellExecuteExW(&mut sei) };
    if ok == 0 {
        return Err("Administrator permission cancelled or elevation failed".into());
    }
    let mut exit_code: u32 = 0;
    if !sei.hProcess.is_null() {
        unsafe {
            WaitForSingleObject(sei.hProcess, 15_000);
            GetExitCodeProcess(sei.hProcess, &mut exit_code);
            CloseHandle(sei.hProcess);
        }
    }
    Ok(exit_code)
}

fn find_installed_host_exe() -> Option<PathBuf> {
    #[cfg(target_os = "windows")]
    {
        let mut candidates = Vec::new();
        if let Ok(exe) = std::env::current_exe() {
            if let Some(dir) = exe.parent() {
                candidates.push(dir.join("TailRemote.exe"));
            }
        }
        if let Ok(pf) = std::env::var("ProgramFiles") {
            candidates.push(PathBuf::from(pf).join("TailRemote").join("TailRemote.exe"));
        }
        if let Ok(la) = std::env::var("LOCALAPPDATA") {
            candidates.push(PathBuf::from(&la).join("Programs").join("TailRemote").join("TailRemote.exe"));
            candidates.push(PathBuf::from(la).join("TailRemote").join("TailRemote.exe"));
        }
        return candidates.into_iter().find(|p| p.exists());
    }

    #[cfg(target_os = "macos")]
    return macos::find_host();

    #[cfg(target_os = "linux")]
    return linux::find_host();
}

fn read_launch_at_login_sync() -> bool {
    #[cfg(target_os = "windows")]
    {
        let mut cmd = Command::new("reg.exe");
        cmd.args([
            "query",
            r"HKCU\Software\Microsoft\Windows\CurrentVersion\Run",
            "/v",
            "TailRemote",
        ]);
        cmd.creation_flags(CREATE_NO_WINDOW);
        return cmd.output().map(|o| o.status.success()).unwrap_or(false);
    }

    #[cfg(target_os = "linux")]
    return linux::launch_at_login();

    // Only the app itself can read its login item, so the host reports it in /api/status.
    #[cfg(target_os = "macos")]
    return false;
}

fn read_remote_unlock_sync() -> bool {
    #[cfg(target_os = "windows")]
    {
        let mut cmd = Command::new("sc.exe");
        cmd.args(["query", "TailRemote"]);
        cmd.creation_flags(CREATE_NO_WINDOW);
        return cmd.output().map(|o| o.status.success()).unwrap_or(false);
    }

    #[cfg(not(target_os = "windows"))]
    {
        false
    }
}

#[tauri::command]
async fn get_local_system_state() -> LocalSystemState {
    tauri::async_runtime::spawn_blocking(|| {
        let host = find_installed_host_exe();
        let host_web_ok = host.as_ref().map(check_host_web_ok).unwrap_or(false);
        LocalSystemState {
            host_installed: host.is_some(),
            host_web_ok,
            host_path: host.map(|p| p.to_string_lossy().into_owned()),
            launch_at_login: read_launch_at_login_sync(),
            remote_unlock: read_remote_unlock_sync(),
            #[cfg(target_os = "linux")]
            ai_cli: linux::ai_cli(),
            #[cfg(not(target_os = "linux"))]
            ai_cli: None,
            app_version: env!("CARGO_PKG_VERSION"),
        }
    })
    .await
    .unwrap_or(LocalSystemState {
        host_installed: false,
        host_web_ok: false,
        host_path: None,
        launch_at_login: false,
        remote_unlock: false,
        ai_cli: None,
        app_version: env!("CARGO_PKG_VERSION"),
    })
}

#[tauri::command]
async fn set_launch_at_login(enabled: bool) -> Result<bool, String> {
    tauri::async_runtime::spawn_blocking(move || {
        #[cfg(target_os = "windows")]
        {
            let run_key = r"HKCU\Software\Microsoft\Windows\CurrentVersion\Run";
            if enabled {
                let target = find_installed_host_exe()
                    .or_else(|| std::env::current_exe().ok())
                    .ok_or_else(|| "Could not find TailRemote executable".to_string())?;
                let value = if target
                    .file_name()
                    .and_then(|n| n.to_str())
                    .map(|n| n.eq_ignore_ascii_case("TailRemote.exe"))
                    .unwrap_or(false)
                {
                    format!("\"{}\" --tray", target.display())
                } else {
                    format!("\"{}\"", target.display())
                };
                let mut cmd = Command::new("reg.exe");
                cmd.args(["add", run_key, "/v", "TailRemote", "/t", "REG_SZ", "/d", &value, "/f"]);
                cmd.creation_flags(CREATE_NO_WINDOW);
                let out = cmd.output().map_err(|e| e.to_string())?;
                if !out.status.success() {
                    return Err("Could not update Windows startup entry".into());
                }
            } else {
                let mut cmd = Command::new("reg.exe");
                cmd.args(["delete", run_key, "/v", "TailRemote", "/f"]);
                cmd.creation_flags(CREATE_NO_WINDOW);
                let _ = cmd.output();
            }
            let mut mark = Command::new("reg.exe");
            mark.args([
                "add",
                r"HKCU\Software\TailRemote",
                "/v",
                "ConfiguredLoginItem",
                "/t",
                "REG_DWORD",
                "/d",
                "1",
                "/f",
            ]);
            mark.creation_flags(CREATE_NO_WINDOW);
            let _ = mark.output();
            return Ok(read_launch_at_login_sync());
        }

        #[cfg(target_os = "linux")]
        {
            linux::set_launch_at_login(enabled)?;
            return Ok(read_launch_at_login_sync());
        }

        #[cfg(target_os = "macos")]
        {
            let _ = enabled;
            Err("Start TailRemote first to change this setting".into())
        }
    })
    .await
    .map_err(|e| e.to_string())?
}

#[tauri::command]
async fn set_remote_unlock(enabled: bool) -> Result<bool, String> {
    tauri::async_runtime::spawn_blocking(move || {
        #[cfg(target_os = "windows")]
        {
            let host = find_installed_host_exe()
                .ok_or_else(|| "TailRemote host executable not found".to_string())?;
            if enabled && !check_host_web_ok(&host) {
                return Err("Host installation is missing its Web folder. Run the TailRemote Windows Setup installer first.".into());
            }
            let arg = if enabled { "--install-service" } else { "--uninstall-service" };
            let code = run_elevated_exact(&host, arg)?;
            let actual = read_remote_unlock_sync();
            if actual == enabled {
                return Ok(actual);
            }
            if code != 0 {
                return Err(format!("Service update failed (exit code {code})"));
            }
            return Ok(actual);
        }

        #[cfg(not(target_os = "windows"))]
        {
            let _ = enabled;
            Err("Start TailRemote first to change this setting".into())
        }
    })
    .await
    .map_err(|e| e.to_string())?
}

#[tauri::command]
async fn start_host_process() -> Result<(), String> {
    tauri::async_runtime::spawn_blocking(|| {
        let host = find_installed_host_exe()
            .ok_or_else(|| "TailRemote host executable not found".to_string())?;
        if !check_host_web_ok(&host) {
            return Err("Host installation is missing its Web folder. Please run TailRemote Windows Setup.".into());
        }
        #[cfg(target_os = "windows")]
        {
            if read_remote_unlock_sync() {
                let _ = run_elevated_exact(&host, "--start-service")?;
                return Ok(());
            }
        }
        launch_host(&host)
    })
    .await
    .map_err(|e| e.to_string())?
}

/// Runs a host command that also works while the host is not running. Linux only: on the other
/// systems only the running host can look for devices and wake them.
async fn offline_host_command(args: Vec<String>) -> Result<String, String> {
    #[cfg(target_os = "linux")]
    return tauri::async_runtime::spawn_blocking(move || {
        linux::host_command(&args.iter().map(String::as_str).collect::<Vec<_>>())
    })
    .await
    .map_err(|e| e.to_string())?;

    #[cfg(not(target_os = "linux"))]
    {
        let _ = args;
        Err("TailRemote host is not running".into())
    }
}

/// The same JSON list as `GET /api/peers`.
#[tauri::command]
async fn offline_peers() -> Result<String, String> {
    offline_host_command(vec!["peers".into()]).await
}

/// The same JSON as `POST /api/wake`.
#[tauri::command]
async fn offline_wake(peer: String) -> Result<String, String> {
    offline_host_command(vec!["wake".into(), "--".into(), peer]).await
}

fn launch_host(host: &PathBuf) -> Result<(), String> {
    #[cfg(target_os = "windows")]
    {
        let mut cmd = Command::new(host);
        if let Some(dir) = host.parent() {
            cmd.current_dir(dir);
        }
        cmd.arg("--tray");
        cmd.creation_flags(CREATE_NO_WINDOW);
        return cmd.spawn().map(|_| ()).map_err(|e| e.to_string());
    }

    #[cfg(target_os = "macos")]
    return macos::start_host(host);

    #[cfg(target_os = "linux")]
    return linux::start_host(host);
}

fn parse_semver(raw: &str) -> Option<(u32, u32, u32)> {
    let clean = raw.trim().trim_start_matches(['v', 'V']);
    let core = clean.split(['-', '+']).next()?;
    let mut parts = core.split('.');
    let major = parts.next()?.parse::<u32>().ok()?;
    let minor = parts.next()?.parse::<u32>().ok()?;
    let patch = parts.next().and_then(|s| s.parse::<u32>().ok()).unwrap_or(0);
    Some((major, minor, patch))
}

#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
struct OfflineUpdateResult {
    ok: bool,
    current_version: String,
    update_available: bool,
    available: Option<String>,
    notes: Option<String>,
    release_url: Option<String>,
    error: Option<String>,
}

#[tauri::command]
async fn check_github_update(current_version: Option<String>) -> OfflineUpdateResult {
    tauri::async_runtime::spawn_blocking(move || github_update(current_version))
    .await
    .unwrap_or_else(|e| OfflineUpdateResult {
        ok: false,
        current_version: env!("CARGO_PKG_VERSION").to_string(),
        update_available: false,
        available: None,
        notes: None,
        release_url: None,
        error: Some(e.to_string()),
    })
}

/// Asks for the newest release while no host can do it.
fn github_update(current_version: Option<String>) -> OfflineUpdateResult {
    let current = current_version
        .filter(|s| !s.trim().is_empty())
        .unwrap_or_else(|| env!("CARGO_PKG_VERSION").to_string());
    let api_url = "https://api.github.com/repos/Mailo037/tailremote/releases/latest";

    let raw_json: Result<String, String> = {
        #[cfg(target_os = "windows")]
        {
            let script = format!(
                "$ProgressPreference='SilentlyContinue'; $r = Invoke-WebRequest -UseBasicParsing -Headers @{{'User-Agent'='TailRemote-Hub/{current}';'Accept'='application/vnd.github+json'}} -Uri '{api_url}' -TimeoutSec 10; $r.Content"
            );
            let mut cmd = Command::new("powershell.exe");
            cmd.args(["-NoProfile", "-NonInteractive", "-WindowStyle", "Hidden", "-Command", &script]);
            cmd.creation_flags(CREATE_NO_WINDOW);
            match cmd.output() {
                Ok(o) if o.status.success() => Ok(String::from_utf8_lossy(&o.stdout).into_owned()),
                Ok(o) => Err(String::from_utf8_lossy(&o.stderr).trim().to_string()),
                Err(e) => Err(e.to_string()),
            }
        }
        #[cfg(not(target_os = "windows"))]
        {
            let mut cmd = Command::new("curl");
            cmd.args([
                "-fsSL",
                "--max-time",
                "10",
                "-H",
                "Accept: application/vnd.github+json",
                "-A",
                &format!("TailRemote-Hub/{current}"),
                api_url,
            ]);
            match cmd.output() {
                Ok(o) if o.status.success() => Ok(String::from_utf8_lossy(&o.stdout).into_owned()),
                Ok(o) => Err(String::from_utf8_lossy(&o.stderr).trim().to_string()),
                Err(e) => Err(e.to_string()),
            }
        }
    };

    let body = match raw_json {
        Ok(b) => b,
        Err(e) => {
            return OfflineUpdateResult {
                ok: false,
                current_version: current,
                update_available: false,
                available: None,
                notes: None,
                release_url: None,
                error: Some(if e.is_empty() { "Could not reach GitHub releases".into() } else { e }),
            };
        }
    };

    let parsed: serde_json::Value = match serde_json::from_str(&body) {
        Ok(v) => v,
        Err(e) => {
            return OfflineUpdateResult {
                ok: false,
                current_version: current,
                update_available: false,
                available: None,
                notes: None,
                release_url: None,
                error: Some(e.to_string()),
            };
        }
    };

    let tag = parsed.get("tag_name").and_then(|v| v.as_str()).unwrap_or("");
    let latest = tag.trim_start_matches(['v', 'V']).to_string();
    let notes = parsed
        .get("body")
        .and_then(|v| v.as_str())
        .map(|s| s.trim().to_string())
        .filter(|s| !s.is_empty());
    let release_url = parsed
        .get("html_url")
        .and_then(|v| v.as_str())
        .map(|s| s.to_string());

    let is_newer = match (parse_semver(&current), parse_semver(&latest)) {
        (Some(cur), Some(lat)) => lat > cur,
        _ => false,
    };

    OfflineUpdateResult {
        ok: true,
        current_version: current,
        update_available: is_newer,
        available: if is_newer { Some(latest) } else { None },
        notes,
        release_url,
        error: None,
    }
}

/// The host this Hub was installed with, if any.
fn bundled_host() -> Option<PathBuf> {
    #[cfg(target_os = "windows")]
    {
        let host = std::env::current_exe().ok()?.with_file_name("TailRemote.exe");
        return host.exists().then_some(host);
    }

    #[cfg(target_os = "macos")]
    return macos::bundled_host();

    #[cfg(target_os = "linux")]
    return linux::find_host();
}

/// The Hub only shows a tray icon when no host does. Linux never gets one: many desktops have
/// no tray, so a window hidden there could not be reached again.
fn owns_tray() -> bool {
    !cfg!(target_os = "linux") && bundled_host().is_none()
}

#[cfg(target_os = "windows")]
fn claim_instance(background: bool) -> Option<ShowSignal> {
    use std::ffi::OsStr;
    use std::os::windows::ffi::OsStrExt;
    use std::ptr;

    #[link(name = "kernel32")]
    extern "system" {
        fn CreateMutexW(lpMutexAttributes: *mut std::ffi::c_void, bInitialOwner: i32, lpName: *const u16) -> *mut std::ffi::c_void;
        fn CreateEventW(lpAttributes: *mut std::ffi::c_void, bManualReset: i32, bInitialState: i32, lpName: *const u16) -> *mut std::ffi::c_void;
        fn SetEvent(hEvent: *mut std::ffi::c_void) -> i32;
        fn GetLastError() -> u32;
    }
    #[link(name = "user32")]
    extern "system" {
        fn AllowSetForegroundWindow(dwProcessId: u32) -> i32;
    }

    let wide = |s: &str| OsStr::new(s).encode_wide().chain(std::iter::once(0)).collect::<Vec<u16>>();
    let show = unsafe { CreateEventW(ptr::null_mut(), 0, 0, wide("Local\\TailRemote.Hub.Show").as_ptr()) };
    let handle = unsafe { CreateMutexW(ptr::null_mut(), 0, wide("Local\\TailRemote.Hub").as_ptr()) };
    if handle.is_null() {
        return None;
    }
    const ERROR_ALREADY_EXISTS: u32 = 183;
    if unsafe { GetLastError() } == ERROR_ALREADY_EXISTS {
        if !background {
            const ASFW_ANY: u32 = u32::MAX;
            unsafe {
                AllowSetForegroundWindow(ASFW_ANY);
                SetEvent(show);
            }
        }
        return None;
    }
    Some(ShowSignal(show))
}

/// Set by later launches that want the window. The process keeps the handles until it exits.
#[cfg(target_os = "windows")]
struct ShowSignal(*mut std::ffi::c_void);

// An event handle works from any thread.
#[cfg(target_os = "windows")]
unsafe impl Send for ShowSignal {}

#[cfg(target_os = "windows")]
impl ShowSignal {
    fn listen(self, on_show: impl Fn() + Send + 'static) {
        #[link(name = "kernel32")]
        extern "system" {
            fn WaitForSingleObject(hHandle: *mut std::ffi::c_void, dwMilliseconds: u32) -> u32;
        }
        std::thread::spawn(move || {
            let signal = self;
            while unsafe { WaitForSingleObject(signal.0, u32::MAX) } == 0 {
                on_show();
            }
        });
    }
}

/// Starts the bundled host if nothing answers on its port. Not on Linux, where the host is a
/// service the user may have stopped on purpose.
#[cfg(not(target_os = "linux"))]
fn autostart_bundled_host() {
    let Some(host) = bundled_host().filter(check_host_web_ok) else {
        return;
    };
    let running = std::net::TcpStream::connect_timeout(
        &std::net::SocketAddr::from(([127, 0, 0, 1], api_port())),
        Duration::from_millis(250),
    )
    .is_ok();
    if !running {
        let _ = launch_host(&host);
    }
}

fn create_main_window(app: &tauri::AppHandle) -> tauri::Result<()> {
    #[cfg(target_os = "macos")]
    app.set_activation_policy(tauri::ActivationPolicy::Regular)?;
    let config = &app.config().app.windows[0];
    tauri::WebviewWindowBuilder::from_config(app, config)?.build().map(|_| ())
}

/// `activation` is the token of the launch that asked for the window. Only Wayland uses it.
/// Opens the window first if the Hub runs in the background.
fn show_main_window(app: &tauri::AppHandle, activation: &str) {
    let Some(w) = app.get_webview_window("main") else {
        let (app, activation) = (app.clone(), activation.to_string());
        // Creating a window on the main thread can hang on Windows.
        std::thread::spawn(move || {
            if create_main_window(&app).is_ok() {
                let handle = app.clone();
                let _ = app.run_on_main_thread(move || {
                    if handle.get_webview_window("main").is_some() {
                        show_main_window(&handle, &activation);
                    }
                });
            }
        });
        return;
    };
    let _ = w.unminimize();
    let _ = w.show();
    #[cfg(target_os = "linux")]
    linux::present(&w, activation);
    #[cfg(not(target_os = "linux"))]
    let _ = activation;
    let _ = w.set_focus();
}

#[tauri::command]
fn window_minimize(window: tauri::Window) {
    let _ = window.minimize();
}

#[tauri::command]
fn window_close(window: tauri::Window, app: tauri::AppHandle) {
    if owns_tray() {
        let _ = window.hide();
    } else if alerts::enabled(&app) {
        let _ = window.destroy();
    } else {
        app.exit(0);
    }
}

#[tauri::command]
fn window_quit(app: tauri::AppHandle) {
    app.exit(0);
}

#[cfg_attr(mobile, tauri::mobile_entry_point)]
pub fn run() {
    let args: Vec<String> = std::env::args_os().skip(1).map(|a| a.to_string_lossy().into_owned()).collect();
    if args.first().is_some_and(|a| a == cli::ARGUMENT) {
        std::process::exit(cli::run(&args[1..]));
    }
    #[cfg(target_os = "windows")]
    if args.first().is_some_and(|a| a == keys::ARGUMENT) {
        std::process::exit(keys::run());
    }
    let background = args.iter().any(|a| a == alerts::BACKGROUND_FLAG);

    #[cfg(target_os = "windows")]
    let Some(show_signal) = claim_instance(background) else {
        return;
    };

    #[cfg(unix)]
    let Some(instance) = unix::claim_instance(!background) else {
        return;
    };

    #[cfg(target_os = "linux")]
    {
        linux::prepare_webview_env();
        linux::set_app_id();
    }

    #[cfg(not(target_os = "linux"))]
    if !background {
        std::thread::spawn(autostart_bundled_host);
    }

    tauri::Builder::default()
        .manage(std::sync::Arc::new(alerts::Alerts::default()))
        .setup(move |app| {
            alerts::start(app.handle());
            if !background {
                create_main_window(app.handle())?;
            } else if !alerts::enabled(app.handle()) {
                // A leftover startup entry.
                std::process::exit(0);
            } else {
                #[cfg(target_os = "macos")]
                app.set_activation_policy(tauri::ActivationPolicy::Accessory);
            }

            #[cfg(target_os = "windows")]
            {
                let handle = app.handle().clone();
                show_signal.listen(move || {
                    let target = handle.clone();
                    let _ = handle.run_on_main_thread(move || show_main_window(&target, ""));
                });
            }

            #[cfg(target_os = "linux")]
            linux::install_input_guard();

            #[cfg(unix)]
            {
                let handle = app.handle().clone();
                instance.listen(move |activation| {
                    let target = handle.clone();
                    let _ = handle
                        .run_on_main_thread(move || show_main_window(&target, &activation));
                });
            }

            if owns_tray() {
                let open_item = MenuItem::with_id(app, "open", "Open TailRemote", true, None::<&str>)?;
                let quit_item = MenuItem::with_id(app, "quit", "Quit", true, None::<&str>)?;
                let menu = Menu::with_items(app, &[&open_item, &quit_item])?;

                let mut tray_builder = TrayIconBuilder::with_id("main-tray")
                    .menu(&menu)
                    .tooltip("TailRemote")
                    .show_menu_on_left_click(false)
                    .on_menu_event(|app, event| match event.id.as_ref() {
                        "open" => show_main_window(app, ""),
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
                            show_main_window(tray.app_handle(), "");
                        }
                    });

                if let Some(icon) = app.default_window_icon() {
                    tray_builder = tray_builder.icon(icon.clone());
                }
                let _ = tray_builder.build(app)?;
            }
            Ok(())
        })
        .on_window_event(|window, event| {
            #[cfg(target_os = "macos")]
            if matches!(event, tauri::WindowEvent::Destroyed) && window.label() == "main" {
                let _ = window.app_handle().set_activation_policy(tauri::ActivationPolicy::Accessory);
            }
            // The system close button must act like the one in the page.
            if let tauri::WindowEvent::CloseRequested { api, .. } = event {
                if window.label() == alerts::WINDOW {
                    alerts::dismiss_all(window.app_handle());
                } else if owns_tray() {
                    api.prevent_close();
                    let _ = window.hide();
                }
            }
        })
        .invoke_handler(tauri::generate_handler![
            alerts::alerts_answer,
            alerts::alerts_dismiss,
            alerts::alerts_enabled,
            alerts::alerts_fit,
            alerts::alerts_list,
            alerts::alerts_set_enabled,
            alerts::alerts_test,
            get_env_info,
            get_local_system_state,
            set_launch_at_login,
            set_remote_unlock,
            start_host_process,
            check_github_update,
            host_request,
            offline_peers,
            offline_wake,
            paths::measure_paths,
            peer::peer_request,
            render_qr_svg,
            tailscale_status,
            tailscale_turn_on,
            open_url,
            open_ai_cli,
            window_minimize,
            window_close,
            window_quit,
        ])
        .build(tauri::generate_context!())
        .expect("error while starting TailRemote Hub")
        .run(|app, event| match event {
            // Without a code the last window closed. The Hub still waits for prompts of other PCs.
            tauri::RunEvent::ExitRequested { api, code: None, .. } if alerts::enabled(app) => {
                api.prevent_exit();
            }
            #[cfg(target_os = "macos")]
            tauri::RunEvent::Reopen { .. } => show_main_window(app, ""),
            _ => {}
        });
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn semver_parsing_and_comparison() {
        assert_eq!(parse_semver("v2.6.2"), Some((2, 6, 2)));
        assert_eq!(parse_semver("2.6.1-rc1+build"), Some((2, 6, 1)));
        assert_eq!(parse_semver("2.6"), Some((2, 6, 0)));
        assert_eq!(parse_semver("invalid"), None);
        assert!(parse_semver("v2.6.2") > parse_semver("2.6.1"));
        assert!(parse_semver("2.6.1") == parse_semver("v2.6.1"));
    }

    #[test]
    fn default_port_matches_the_host() {
        let host_default = if cfg!(target_os = "linux") { 7442 } else { 17581 };
        assert_eq!(DEFAULT_API_PORT, host_default);
    }

    #[test]
    fn local_key_validation() {
        let valid = "0123456789abcdef".repeat(4);
        assert!(is_valid_local_key(&valid));
        assert!(!is_valid_local_key("short"));
        assert!(!is_valid_local_key(&"0123456789ABCDEF".repeat(4)));
    }

    #[test]
    fn host_web_assets_detection() {
        let base = std::env::temp_dir().join(format!("tailremote-hub-test-{}", std::process::id()));
        let _ = std::fs::remove_dir_all(&base);
        std::fs::create_dir_all(&base).unwrap();
        let fake_exe = base.join("TailRemote.exe");
        std::fs::write(&fake_exe, b"").unwrap();
        #[cfg(target_os = "windows")]
        assert!(!check_host_web_ok(&fake_exe));

        let web_dir = base.join("Web");
        std::fs::create_dir_all(&web_dir).unwrap();
        std::fs::write(web_dir.join("index.html"), b"<html></html>").unwrap();
        assert!(check_host_web_ok(&fake_exe));
        let _ = std::fs::remove_dir_all(&base);
    }
}
