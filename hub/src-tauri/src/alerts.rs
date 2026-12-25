//! Approval prompts (UAC) of the user's Windows PCs, answered from this computer.
//!
//! A thread per PC keeps one request open that the PC answers when a prompt opens or closes. The
//! prompt then shows up here in a small window with a field for the code. No session is needed.

use crate::peer::{self, Call};
use crate::HostResponse;
use serde::{Deserialize, Serialize};
use std::collections::{HashMap, HashSet};
use std::path::PathBuf;
use std::sync::{Arc, Condvar, Mutex, MutexGuard};
use std::time::{Duration, Instant};
use tauri::{AppHandle, Emitter, LogicalPosition, LogicalSize, Manager, WebviewUrl, WebviewWindowBuilder};

pub const WINDOW: &str = "alert";
/// Starts the Hub without a window.
pub const BACKGROUND_FLAG: &str = "--background";

const WIDTH: f64 = 380.0;
const MARGIN: f64 = 16.0;
const MAX_PEERS: usize = 32;
/// Finding devices contacts each of them, so do it rarely.
const PEERS_MAX_AGE: Duration = Duration::from_secs(5 * 60);
const PEERS_RETRY: Duration = Duration::from_secs(30);
const REFUSED_PAUSE: Duration = Duration::from_secs(30);
const OFFLINE_PAUSE: Duration = Duration::from_secs(20);

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
struct Peer {
    id: String,
    dns: String,
    name: String,
    url: String,
}

/// Kept on disk, so the Hub can wait for prompts while no host runs here.
#[derive(Clone, Default, Serialize, Deserialize)]
#[serde(default)]
struct Saved {
    enabled: bool,
    peers: Vec<Peer>,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
pub struct Alert {
    peer: String,
    dns: String,
    name: String,
    id: String,
    revision: String,
    prompt: String,
    image: String,
    test: bool,
}

/// What a PC says about its prompt.
#[derive(Deserialize)]
struct Ask {
    revision: String,
    id: String,
    prompt: String,
    #[serde(default)]
    image: String,
}

#[derive(Default)]
struct State {
    saved: Saved,
    file: Option<PathBuf>,
    supervising: bool,
    watched: HashSet<String>,
    open: Vec<Alert>,
    /// Prompts the user closed here, by PC.
    dismissed: HashMap<String, String>,
}

#[derive(Default)]
pub struct Alerts {
    state: Mutex<State>,
    changed: Condvar,
    window: Mutex<()>,
}

type Shared = Arc<Alerts>;

impl Alerts {
    fn lock(&self) -> MutexGuard<'_, State> {
        self.state.lock().unwrap_or_else(|e| e.into_inner())
    }

    /// Waits, but not longer than the feature stays on.
    fn pause(&self, time: Duration) {
        let end = Instant::now() + time;
        let mut state = self.lock();
        while state.saved.enabled {
            let left = end.saturating_duration_since(Instant::now());
            if left.is_zero() {
                return;
            }
            state = self.changed.wait_timeout(state, left).unwrap_or_else(|e| e.into_inner()).0;
        }
    }

    fn wants(&self, peer: &Peer) -> bool {
        let state = self.lock();
        state.saved.enabled && state.saved.peers.contains(peer)
    }
}

impl State {
    fn save(&self) -> Result<(), String> {
        let file = self.file.as_deref().ok_or("No folder for settings")?;
        if let Some(dir) = file.parent() {
            std::fs::create_dir_all(dir).map_err(|e| e.to_string())?;
        }
        let json = serde_json::to_string(&self.saved).map_err(|e| e.to_string())?;
        std::fs::write(file, json).map_err(|e| e.to_string())
    }

    /// Takes over what a PC reports. Returns whether something visible changed.
    fn apply(&mut self, peer: &Peer, ask: Ask) -> bool {
        let known = matches!(ask.prompt.as_str(), "confirm" | "credentials" | "unreachable");
        if !known || ask.id.is_empty() || self.dismissed.get(&peer.id) == Some(&ask.id) {
            return self.close(&peer.id);
        }
        let alert = Alert {
            peer: peer.id.clone(),
            dns: peer.dns.clone(),
            name: peer.name.clone(),
            id: ask.id,
            revision: ask.revision,
            prompt: ask.prompt,
            image: if is_base64(&ask.image) { ask.image } else { String::new() },
            test: false,
        };
        match self.open.iter_mut().find(|a| a.peer == peer.id) {
            Some(open) if *open == alert => return false,
            Some(open) => *open = alert,
            None => self.open.push(alert),
        }
        true
    }

    fn close(&mut self, peer: &str) -> bool {
        let before = self.open.len();
        self.open.retain(|a| a.peer != peer);
        self.open.len() != before
    }
}

fn is_base64(text: &str) -> bool {
    text.bytes().all(|b| b.is_ascii_alphanumeric() || matches!(b, b'+' | b'/' | b'='))
}

fn is_number(text: &str) -> bool {
    !text.is_empty() && text.len() <= 20 && text.bytes().all(|b| b.is_ascii_digit())
}

/// Only Windows has these prompts. Reads the answer of `GET /api/peers`.
fn windows_peers(json: &str) -> Option<Vec<Peer>> {
    let list: Vec<serde_json::Value> = serde_json::from_str(json).ok()?;
    let text = |row: &serde_json::Value, key: &str| row.get(key).and_then(|v| v.as_str()).unwrap_or_default().to_string();
    Some(
        list.iter()
            .filter(|row| text(row, "os").eq_ignore_ascii_case("windows"))
            .map(|row| Peer {
                id: text(row, "id"),
                dns: text(row, "dns"),
                name: text(row, "name"),
                url: text(row, "url"),
            })
            .filter(|p| !p.id.is_empty() && !p.url.is_empty())
            .take(MAX_PEERS)
            .collect(),
    )
}

fn shared(app: &AppHandle) -> Shared {
    app.state::<Shared>().inner().clone()
}

pub fn enabled(app: &AppHandle) -> bool {
    shared(app).lock().saved.enabled
}

/// Loads the setting and starts waiting for prompts if the user wants that.
pub fn start(app: &AppHandle) {
    let alerts = shared(app);
    let file = app.path().app_config_dir().ok().map(|dir| dir.join("alerts.json"));
    let saved = file
        .as_deref()
        .and_then(|f| std::fs::read_to_string(f).ok())
        .and_then(|raw| serde_json::from_str(&raw).ok())
        .unwrap_or_default();
    {
        let mut state = alerts.lock();
        state.file = file;
        state.saved = saved;
    }
    supervise(app);
}

fn supervise(app: &AppHandle) {
    let alerts = shared(app);
    {
        let mut state = alerts.lock();
        if !state.saved.enabled || state.supervising {
            return;
        }
        state.supervising = true;
    }
    let app = app.clone();
    std::thread::spawn(move || loop {
        start_watching(&app, &alerts);
        let found = crate::host_request_sync("GET", "/api/peers", None, 20_000);
        let peers = found.ok.then(|| windows_peers(&found.body)).flatten();
        let pause = if peers.is_some() { PEERS_MAX_AGE } else { PEERS_RETRY };
        if let Some(peers) = peers {
            let mut state = alerts.lock();
            if state.saved.peers != peers {
                state.saved.peers = peers;
                let _ = state.save();
            }
        }
        start_watching(&app, &alerts);
        alerts.pause(pause);
        let mut state = alerts.lock();
        if !state.saved.enabled {
            state.supervising = false;
            return;
        }
    });
}

fn start_watching(app: &AppHandle, alerts: &Shared) {
    let mut state = alerts.lock();
    if !state.saved.enabled {
        return;
    }
    for peer in state.saved.peers.clone() {
        if state.watched.insert(peer.id.clone()) {
            let (app, alerts) = (app.clone(), alerts.clone());
            std::thread::spawn(move || watch(&app, &alerts, &peer));
        }
    }
}

/// Follows the prompts of one PC until the user turns this off or the PC is gone.
fn watch(app: &AppHandle, alerts: &Shared, peer: &Peer) {
    let mut revision = String::new();
    while alerts.wants(peer) {
        let started = Instant::now();
        let path = if revision.is_empty() { "/api/uac".into() } else { format!("/api/uac?seen={revision}") };
        let res = peer::request(&peer.url, &Call::get(path, 35), None);
        let ask = (res.ok && alerts.wants(peer))
            .then(|| serde_json::from_str::<Ask>(&res.body).ok())
            .flatten()
            .filter(|ask| is_number(&ask.revision) && (ask.id.is_empty() || is_number(&ask.id)));
        match ask {
            Some(ask) => {
                revision = ask.revision.clone();
                if alerts.lock().apply(peer, ask) {
                    refresh_window(app, alerts);
                }
                // A PC that does not hold the request must not keep this thread busy.
                if started.elapsed() < Duration::from_millis(300) {
                    std::thread::sleep(Duration::from_millis(300));
                }
            }
            None => {
                revision.clear();
                if alerts.lock().close(&peer.id) {
                    refresh_window(app, alerts);
                }
                alerts.pause(if res.status == 0 { OFFLINE_PAUSE } else { REFUSED_PAUSE });
            }
        }
    }
    let mut state = alerts.lock();
    state.watched.remove(&peer.id);
    let closed = state.close(&peer.id);
    drop(state);
    if closed {
        refresh_window(app, alerts);
    }
}

/// Opens, updates or closes the window. Not for the main thread: creating a window there can hang.
fn refresh_window(app: &AppHandle, alerts: &Shared) {
    let _one_at_a_time = alerts.window.lock().unwrap_or_else(|e| e.into_inner());
    let empty = alerts.lock().open.is_empty();
    match (app.get_webview_window(WINDOW), empty) {
        (Some(window), true) => {
            let _ = window.destroy();
        }
        (Some(_), false) => {
            let _ = app.emit_to(WINDOW, "alerts-changed", ());
        }
        (None, true) => {}
        (None, false) => {
            let height = 300.0;
            let mut builder = WebviewWindowBuilder::new(app, WINDOW, WebviewUrl::App("alert.html".into()))
                .title("TailRemote")
                .inner_size(WIDTH, height)
                .decorations(false)
                .resizable(false)
                .always_on_top(true)
                .skip_taskbar(true)
                // The user may be typing somewhere else.
                .focused(false)
                .background_color(tauri::window::Color(26, 26, 28, 255));
            if let Some(corner) = corner(app, height) {
                builder = builder.position(corner.x, corner.y);
            }
            let _ = builder.build();
        }
    }
}

/// Where a window of this height sits in the bottom right corner of the main screen.
fn corner(app: &AppHandle, height: f64) -> Option<LogicalPosition<f64>> {
    let monitor = app.primary_monitor().ok()??;
    let area = monitor.work_area();
    let position = area.position.to_logical::<f64>(monitor.scale_factor());
    let size = area.size.to_logical::<f64>(monitor.scale_factor());
    Some(LogicalPosition::new(
        position.x + size.width - WIDTH - MARGIN,
        (position.y + size.height - height - MARGIN).max(position.y),
    ))
}

/// Forgets all open prompts here. They stay open on their PCs.
pub fn dismiss_all(app: &AppHandle) {
    let alerts = shared(app);
    let mut state = alerts.lock();
    for alert in std::mem::take(&mut state.open) {
        state.dismissed.insert(alert.peer, alert.id);
    }
}

#[tauri::command]
pub fn alerts_enabled(app: AppHandle) -> bool {
    enabled(&app)
}

#[tauri::command]
pub async fn alerts_set_enabled(app: AppHandle, enabled: bool) -> Result<bool, String> {
    tauri::async_runtime::spawn_blocking(move || {
        set_autostart(enabled)?;
        let alerts = shared(&app);
        {
            let mut state = alerts.lock();
            state.saved.enabled = enabled;
            state.dismissed.clear();
            if !enabled {
                state.open.clear();
            }
            if let Err(e) = state.save() {
                state.saved.enabled = !enabled;
                return Err(e);
            }
        }
        alerts.changed.notify_all();
        if enabled {
            supervise(&app);
        } else {
            refresh_window(&app, &alerts);
        }
        Ok(enabled)
    })
    .await
    .map_err(|e| e.to_string())?
}

#[tauri::command]
pub fn alerts_list(app: AppHandle) -> Vec<Alert> {
    shared(&app).lock().open.clone()
}

/// Shows a sample prompt. Nothing leaves this computer.
#[tauri::command]
pub async fn alerts_test(app: AppHandle, name: String) {
    let _ = tauri::async_runtime::spawn_blocking(move || {
        let alerts = shared(&app);
        {
            let mut state = alerts.lock();
            state.close("");
            state.open.push(Alert {
                peer: String::new(),
                dns: String::new(),
                name: name.chars().take(64).collect(),
                id: "1".into(),
                revision: "1".into(),
                prompt: "credentials".into(),
                image: String::new(),
                test: true,
            });
        }
        refresh_window(&app, &alerts);
    })
    .await;
}

#[tauri::command]
pub async fn alerts_dismiss(app: AppHandle, peer: String, id: String) {
    let _ = tauri::async_runtime::spawn_blocking(move || {
        let alerts = shared(&app);
        {
            let mut state = alerts.lock();
            state.close(&peer);
            state.dismissed.insert(peer, id);
        }
        refresh_window(&app, &alerts);
    })
    .await;
}

/// Sends the reply to the PC. The window closes when the PC reports that the prompt is gone.
#[tauri::command]
pub async fn alerts_answer(app: AppHandle, peer: String, id: String, allow: bool, code: String) -> HostResponse {
    tauri::async_runtime::spawn_blocking(move || {
        let alerts = shared(&app);
        let url = {
            let mut state = alerts.lock();
            let open = state.open.iter().find(|a| a.peer == peer && a.id == id).map(|a| a.test);
            match open {
                None => return peer::failure("The prompt is closed".into()),
                Some(true) => {
                    state.close(&peer);
                    None
                }
                Some(false) => state.saved.peers.iter().find(|p| p.id == peer).map(|p| p.url.clone()),
            }
        };
        let Some(url) = url else {
            refresh_window(&app, &alerts);
            return HostResponse { ok: true, status: 200, body: String::new(), discovery_complete: None, error: None };
        };
        let body = serde_json::json!({ "id": id, "allow": allow, "code": code }).to_string();
        peer::request(&url, &Call::post("/api/uac", body, 10), None)
    })
    .await
    .unwrap_or_else(|e| peer::failure(e.to_string()))
}

/// Fits the window to its content and keeps it in the corner.
#[tauri::command]
pub async fn alerts_fit(app: AppHandle, height: f64) {
    let Some(window) = app.get_webview_window(WINDOW) else {
        return;
    };
    let height = height.clamp(80.0, 900.0);
    let _ = window.set_size(LogicalSize::new(WIDTH, height));
    if let Some(corner) = corner(&app, height) {
        let _ = window.set_position(corner);
    }
}

/// Lets the Hub start in the background at login.
fn set_autostart(enabled: bool) -> Result<(), String> {
    let hub = std::env::current_exe().map_err(|e| e.to_string())?;
    #[cfg(target_os = "windows")]
    {
        use std::os::windows::process::CommandExt;
        const RUN: &str = r"HKCU\Software\Microsoft\Windows\CurrentVersion\Run";
        const NAME: &str = "TailRemote Alerts";
        let value = format!("\"{}\" {BACKGROUND_FLAG}", hub.display());
        let mut cmd = std::process::Command::new("reg.exe");
        if enabled {
            cmd.args(["add", RUN, "/v", NAME, "/t", "REG_SZ", "/d", &value, "/f"]);
        } else {
            cmd.args(["delete", RUN, "/v", NAME, "/f"]);
        }
        let done = cmd.creation_flags(crate::CREATE_NO_WINDOW).output().map_err(|e| e.to_string())?;
        // Deleting an entry that does not exist fails, and that is fine.
        if enabled && !done.status.success() {
            return Err("Could not update Windows startup entry".into());
        }
        Ok(())
    }
    #[cfg(unix)]
    {
        #[cfg(target_os = "linux")]
        let entry = crate::linux::alerts_autostart(&hub);
        #[cfg(target_os = "macos")]
        let entry = crate::macos::alerts_autostart(&hub);
        let (file, content) = entry.ok_or("Could not update the startup entry")?;
        if !enabled {
            return match std::fs::remove_file(file) {
                Err(e) if e.kind() != std::io::ErrorKind::NotFound => Err(e.to_string()),
                _ => Ok(()),
            };
        }
        if let Some(dir) = file.parent() {
            std::fs::create_dir_all(dir).map_err(|e| e.to_string())?;
        }
        std::fs::write(file, content).map_err(|e| e.to_string())
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn peer() -> Peer {
        Peer { id: "n1".into(), dns: "pc.ts.net".into(), name: "PC".into(), url: "https://pc.ts.net:7443".into() }
    }

    fn ask(revision: &str, id: &str, prompt: &str) -> Ask {
        Ask { revision: revision.into(), id: id.into(), prompt: prompt.into(), image: "aGk=".into() }
    }

    #[test]
    fn prompts_open_change_and_close() {
        let mut state = State::default();
        assert!(!state.apply(&peer(), ask("1", "", "none")));
        assert!(state.apply(&peer(), ask("2", "2", "credentials")));
        assert!(!state.apply(&peer(), ask("2", "2", "credentials")));
        // The same prompt again with a new revision: Windows did not take the code.
        assert!(state.apply(&peer(), ask("3", "2", "credentials")));
        assert_eq!(state.open.len(), 1);
        assert!(state.apply(&peer(), ask("4", "", "none")));
        assert!(state.open.is_empty());
    }

    #[test]
    fn a_closed_prompt_stays_closed_but_the_next_one_shows() {
        let mut state = State::default();
        state.dismissed.insert("n1".into(), "2".into());
        assert!(!state.apply(&peer(), ask("3", "2", "confirm")));
        assert!(state.apply(&peer(), ask("5", "5", "confirm")));
    }

    #[test]
    fn odd_answers_are_ignored() {
        let mut state = State::default();
        assert!(!state.apply(&peer(), ask("1", "1", "<b>")));
        let mut picture = ask("1", "1", "confirm");
        picture.image = "\" onerror=\"".into();
        assert!(state.apply(&peer(), picture));
        assert!(state.open[0].image.is_empty());
        assert!(is_number("133") && !is_number("") && !is_number("1&x=2"));
    }

    #[test]
    fn only_windows_devices_are_asked() {
        let list = r#"[{"id":"a","name":"PC","dns":"pc","os":"windows","url":"https://pc:7443"},
            {"id":"b","name":"Mac","dns":"mac","os":"macOS","url":"https://mac:7443"},
            {"id":"c","name":"Old","os":"windows"}]"#;
        let found = windows_peers(list).unwrap();
        assert_eq!(found.iter().map(|p| p.id.as_str()).collect::<Vec<_>>(), ["a"]);
        assert!(windows_peers("{}").is_none());
    }
}
