//! Linux integration: remote-input guard, systemd autostart, browser and AI helper launch.

use crate::unix::{is_executable, spawn_detached};
use gtk::prelude::*;
use gtk::{gdk, glib};
use std::cell::RefCell;
use std::collections::HashSet;
use std::io::Read;
use std::os::unix::fs::OpenOptionsExt;
use std::path::{Path, PathBuf};
use std::process::{Command, Stdio};

const HOST_UNIT: &str = "tailremote-host.service";

// Covers compositor latency. Both users share one pointer, so a local click this soon after a
// remote one is unlikely. The host writes the mark in linux/src/util/tr_remote_input.c.
const REMOTE_INPUT_WINDOW_MS: u64 = 500;

fn monotonic_ms() -> u64 {
    let mut ts = libc::timespec {
        tv_sec: 0,
        tv_nsec: 0,
    };
    unsafe { libc::clock_gettime(libc::CLOCK_MONOTONIC, &mut ts) };
    ts.tv_sec as u64 * 1000 + ts.tv_nsec as u64 / 1_000_000
}

fn mark_is_recent(mark: [u8; 8], now: u64) -> bool {
    let last = u64::from_ne_bytes(mark);
    last <= now && now - last < REMOTE_INPUT_WINDOW_MS
}

fn mark_in(dir: &Path) -> Option<[u8; 8]> {
    let mut file = std::fs::OpenOptions::new()
        .read(true)
        .custom_flags(libc::O_NOFOLLOW | libc::O_NONBLOCK)
        .open(dir.join("tailremote-remote-input"))
        .ok()?;
    let mut mark = [0u8; 8];
    file.read_exact(&mut mark).ok()?;
    Some(mark)
}

/// True while a press the user sees was most likely injected by the TailRemote host.
fn remote_input_recent() -> bool {
    let Some(dir) = std::env::var_os("XDG_RUNTIME_DIR").map(PathBuf::from) else {
        return false;
    };
    dir.is_absolute() && mark_in(&dir).is_some_and(|mark| mark_is_recent(mark, monotonic_ms()))
}

fn is_pointer_press(kind: gdk::ffi::GdkEventType) -> bool {
    matches!(
        kind,
        gdk::ffi::GDK_BUTTON_PRESS
            | gdk::ffi::GDK_DOUBLE_BUTTON_PRESS
            | gdk::ffi::GDK_TRIPLE_BUTTON_PRESS
            | gdk::ffi::GDK_TOUCH_BEGIN
    )
}

/// Hardware keys whose first press came from a remote viewer.
///
/// GTK repeats a held key by itself, long after the host's mark has expired. A dropped key
/// therefore stays dropped until it is released. Losing the focus must not clear it: the key may
/// still be held when the focus returns. If the release went to another window, the next tap of
/// that key is dropped too and its release frees the key.
#[derive(Default)]
struct HeldKeys(HashSet<u16>);

impl HeldKeys {
    /// Returns whether the web view may see this press or repeat.
    fn press(&mut self, key: u16, remote: bool) -> bool {
        if remote {
            self.0.insert(key);
        }
        !self.0.contains(&key)
    }

    fn release(&mut self, key: u16) {
        self.0.remove(&key);
    }
}

thread_local! {
    static HELD_KEYS: RefCell<HeldKeys> = RefCell::default();
}

/// `event` must be a valid GDK event.
unsafe fn allow_event(event: *const gdk::ffi::GdkEvent) -> bool {
    let kind = (*event).type_;
    match kind {
        gdk::ffi::GDK_KEY_PRESS => {
            let key = (*event).key.hardware_keycode;
            let remote = remote_input_recent();
            HELD_KEYS.with(|held| held.borrow_mut().press(key, remote))
        }
        gdk::ffi::GDK_KEY_RELEASE => {
            let key = (*event).key.hardware_keycode;
            HELD_KEYS.with(|held| held.borrow_mut().release(key));
            true
        }
        _ => !is_pointer_press(kind) || !remote_input_recent(),
    }
}

unsafe extern "C" fn filter_event(event: *mut gdk::ffi::GdkEvent, _: glib::ffi::gpointer) {
    if !event.is_null() && allow_event(event) {
        gtk::ffi::gtk_main_do_event(event);
    }
}

/// Drops presses and typing that a remote viewer injects, before the web view sees them.
/// Call on the main thread after GTK is initialised.
pub fn install_input_guard() {
    unsafe { gdk::ffi::gdk_event_handler_set(Some(filter_event), std::ptr::null_mut(), None) };
}

/// Uses the desktop file's name as the window class, so docks and taskbars show the right
/// icon and group. Call before GTK is initialised.
pub fn set_app_id() {
    glib::set_prgname(Some("tailremote"));
}

/// Runs a one-shot host command that answers with JSON. Works while no host is running.
pub fn host_command(args: &[&str]) -> Result<String, String> {
    let host = find_host().ok_or("TailRemote host executable not found")?;
    let out = Command::new(host)
        .args(args)
        .stdin(Stdio::null())
        .output()
        .map_err(|e| e.to_string())?;
    command_reply(out.status.success(), &out.stdout)
}

/// Host commands print JSON on success and on failure. Older hosts print only a usage text.
fn command_reply(success: bool, stdout: &[u8]) -> Result<String, String> {
    let json: serde_json::Value =
        serde_json::from_slice(stdout).map_err(|_| "TailRemote host gave no answer".to_string())?;
    if success {
        return Ok(json.to_string());
    }
    Err(json["error"].as_str().unwrap_or("TailRemote host command failed").to_string())
}

/// Raises the window. Wayland only allows it with the launcher's activation token.
pub fn present(window: &tauri::WebviewWindow, token: &str) {
    if let Ok(gtk_window) = window.gtk_window() {
        if !token.is_empty() {
            gtk_window.set_startup_id(token);
        }
        gtk_window.present();
    }
}

/// WebKitGTK shows an empty window with the DMA-BUF renderer on many NVIDIA driver setups.
/// Call before any other thread starts.
pub fn prepare_webview_env() {
    const KEY: &str = "WEBKIT_DISABLE_DMABUF_RENDERER";
    if std::env::var_os(KEY).is_none() && Path::new("/proc/driver/nvidia/version").exists() {
        std::env::set_var(KEY, "1");
    }
}

pub fn in_path(name: &str) -> bool {
    std::env::var_os("PATH")
        .is_some_and(|path| std::env::split_paths(&path).any(|dir| is_executable(&dir.join(name))))
}

pub fn find_host() -> Option<PathBuf> {
    let mut candidates = Vec::new();
    if let Ok(exe) = std::env::current_exe() {
        if let Some(dir) = exe.parent() {
            candidates.push(dir.join("tailremote"));
            // Packages install the Hub to <prefix>/lib/tailremote/.
            if let Some(prefix) = dir.parent().and_then(Path::parent) {
                candidates.push(prefix.join("bin/tailremote"));
            }
        }
    }
    candidates.push("/usr/bin/tailremote".into());
    candidates.push("/usr/local/bin/tailremote".into());
    candidates.into_iter().find(|p| is_executable(p))
}

#[derive(Clone, Copy, Debug, PartialEq)]
enum UnitState {
    Enabled,
    Disabled,
    Unavailable,
}

fn parse_unit_state(success: bool, stdout: &str) -> UnitState {
    match stdout.trim() {
        "enabled" | "enabled-runtime" if success => UnitState::Enabled,
        "disabled" | "static" | "indirect" | "masked" | "masked-runtime" => UnitState::Disabled,
        _ => UnitState::Unavailable,
    }
}

fn host_unit_state() -> UnitState {
    Command::new("systemctl")
        .args(["--user", "is-enabled", HOST_UNIT])
        .stdin(Stdio::null())
        .output()
        .map(|o| parse_unit_state(o.status.success(), &String::from_utf8_lossy(&o.stdout)))
        .unwrap_or(UnitState::Unavailable)
}

fn systemctl(args: &[&str]) -> bool {
    Command::new("systemctl")
        .arg("--user")
        .args(args)
        .stdin(Stdio::null())
        .output()
        .is_ok_and(|o| o.status.success())
}

fn autostart_dir() -> Option<PathBuf> {
    let config = std::env::var_os("XDG_CONFIG_HOME")
        .filter(|v| !v.is_empty())
        .map(PathBuf::from)
        .or_else(|| Some(PathBuf::from(std::env::var_os("HOME")?).join(".config")))?;
    Some(config.join("autostart"))
}

fn autostart_file() -> Option<PathBuf> {
    Some(autostart_dir()?.join("tailremote.desktop"))
}

/// File and content that start the Hub in the background at login.
pub fn alerts_autostart(hub: &Path) -> Option<(PathBuf, String)> {
    let entry = format!(
        "[Desktop Entry]\nType=Application\nName=TailRemote Alerts\nExec=\"{}\" {}\nNoDisplay=true\nX-GNOME-Autostart-enabled=true\n",
        hub.display(),
        crate::alerts::BACKGROUND_FLAG
    );
    Some((autostart_dir()?.join("tailremote-alerts.desktop"), entry))
}

fn desktop_entry_enabled(entry: &str) -> bool {
    !entry
        .lines()
        .any(|l| l.starts_with("Hidden=true") || l.starts_with("X-GNOME-Autostart-enabled=false"))
}

fn autostart_entry(host: &Path) -> String {
    format!(
        "[Desktop Entry]\nType=Application\nName=TailRemote\nExec=\"{}\" up\nX-GNOME-Autostart-enabled=true\n",
        host.display()
    )
}

pub fn launch_at_login() -> bool {
    host_unit_state() == UnitState::Enabled
        || autostart_file()
            .and_then(|p| std::fs::read_to_string(p).ok())
            .is_some_and(|entry| desktop_entry_enabled(&entry))
}

/// Prefers the packaged systemd user service and falls back to an XDG autostart entry.
pub fn set_launch_at_login(enabled: bool) -> Result<(), String> {
    let failed = || "Could not update the startup entry".to_string();
    let file = autostart_file();
    let remove_entry = || match file.as_deref().map(std::fs::remove_file) {
        Some(Err(e)) if e.kind() != std::io::ErrorKind::NotFound => Err(e.to_string()),
        _ => Ok(()),
    };
    let unit = host_unit_state();

    if !enabled {
        let removed = remove_entry();
        if unit == UnitState::Enabled && !systemctl(&["disable", HOST_UNIT]) {
            return Err(failed());
        }
        return removed;
    }

    if unit != UnitState::Unavailable {
        systemctl(&["daemon-reload"]);
        if !systemctl(&["reenable", HOST_UNIT]) && !systemctl(&["enable", HOST_UNIT]) {
            return Err(failed());
        }
        return remove_entry();
    }

    let file = file.as_deref().ok_or_else(failed)?;
    let host = find_host().ok_or_else(|| "TailRemote host executable not found".to_string())?;
    if let Some(dir) = file.parent() {
        std::fs::create_dir_all(dir).map_err(|e| e.to_string())?;
    }
    std::fs::write(file, autostart_entry(&host)).map_err(|e| e.to_string())
}

pub fn start_host(host: &Path) -> Result<(), String> {
    if host_unit_state() != UnitState::Unavailable && systemctl(&["start", HOST_UNIT]) {
        return Ok(());
    }
    // Without a command the host opens its window instead of serving.
    spawn_detached(Command::new(host).arg("up"))
}

#[derive(Debug, PartialEq)]
enum Browser {
    Flatpak(&'static str),
    Native(&'static str),
}

const FLATPAK_BROWSERS: &[&str] = &[
    "com.google.Chrome",
    "com.google.ChromeDev",
    "com.microsoft.Edge",
    "com.microsoft.EdgeDev",
    "com.brave.Browser",
    "org.chromium.Chromium",
    "io.github.ungoogled_software.ungoogled_chromium",
    "net.imput.helium",
    "com.vivaldi.Vivaldi",
];

/// Default-browser desktop ids and the commands to try for each, in order.
const BROWSER_COMMANDS: &[(&[&str], &[&str])] = &[
    (
        &["google-chrome", "google-chrome-stable", "com.google.chrome"],
        &["google-chrome-stable", "google-chrome"],
    ),
    (
        &["google-chrome-beta"],
        &["google-chrome-beta", "google-chrome-stable", "google-chrome"],
    ),
    (
        &["google-chrome-unstable", "google-chrome-dev", "com.google.chromedev"],
        &["google-chrome-unstable", "google-chrome-stable", "google-chrome"],
    ),
    (
        &["google-chrome-canary"],
        &["google-chrome-canary", "google-chrome-stable", "google-chrome"],
    ),
    (
        &["microsoft-edge", "microsoft-edge-stable", "com.microsoft.edge"],
        &["microsoft-edge-stable", "microsoft-edge"],
    ),
    (
        &["microsoft-edge-beta"],
        &["microsoft-edge-beta", "microsoft-edge-stable", "microsoft-edge"],
    ),
    (
        &["microsoft-edge-dev", "com.microsoft.edgedev"],
        &["microsoft-edge-dev", "microsoft-edge-stable", "microsoft-edge"],
    ),
    (
        &["brave", "brave-browser", "brave-browser-stable", "com.brave.browser"],
        &["brave-browser", "brave", "brave-browser-stable"],
    ),
    (
        &["brave-browser-beta"],
        &["brave-browser-beta", "brave-browser", "brave"],
    ),
    (
        &["brave-browser-nightly"],
        &["brave-browser-nightly", "brave-browser", "brave"],
    ),
    (
        &[
            "chromium",
            "chromium-browser",
            "ungoogled-chromium",
            "org.chromium.chromium",
            "io.github.ungoogled_software.ungoogled_chromium",
        ],
        &["chromium", "chromium-browser"],
    ),
    (
        &["helium", "helium-browser", "net.imput.helium"],
        &["helium", "helium-browser"],
    ),
    (
        &["vivaldi", "vivaldi-stable", "com.vivaldi.vivaldi"],
        &["vivaldi-stable", "vivaldi"],
    ),
    (
        &["vivaldi-snapshot"],
        &["vivaldi-snapshot", "vivaldi-stable", "vivaldi"],
    ),
];

/// The default browser if it can open app windows, otherwise the first Chromium browser found.
fn select_browser(
    default_id: &str,
    in_path: impl Fn(&str) -> bool,
    has_flatpak: impl Fn(&str) -> bool,
) -> Option<Browser> {
    let id = default_id.trim().to_ascii_lowercase();
    let id = id.strip_suffix(".desktop").unwrap_or(&id);

    if let Some(app) = FLATPAK_BROWSERS.iter().copied().find(|a| a.eq_ignore_ascii_case(id)) {
        if in_path("flatpak") && has_flatpak(app) {
            return Some(Browser::Flatpak(app));
        }
    }
    BROWSER_COMMANDS
        .iter()
        .find(|(ids, _)| ids.contains(&id))
        .into_iter()
        .chain(BROWSER_COMMANDS)
        .flat_map(|(_, commands)| commands.iter().copied())
        .find(|c| in_path(c))
        .map(Browser::Native)
}

fn has_flatpak_app(app: &str) -> bool {
    let home = std::env::var_os("HOME").map(PathBuf::from);
    [
        Some(PathBuf::from("/var/lib/flatpak/app")),
        std::env::var_os("XDG_DATA_HOME").map(|d| PathBuf::from(d).join("flatpak/app")),
        home.map(|h| h.join(".local/share/flatpak/app")),
    ]
    .into_iter()
    .flatten()
    .any(|base| base.join(app).is_dir())
}

/// Opens a viewer in its own window. Returns false if no suitable browser is installed.
pub fn open_app_window(url: &str) -> bool {
    if in_path("omarchy-launch-webapp") {
        return spawn_detached(Command::new("omarchy-launch-webapp").arg(url)).is_ok();
    }
    let default_id = Command::new("xdg-settings")
        .args(["get", "default-web-browser"])
        .stdin(Stdio::null())
        .output()
        .map(|o| String::from_utf8_lossy(&o.stdout).into_owned())
        .unwrap_or_default();
    let app_arg = format!("--app={url}");
    match select_browser(&default_id, in_path, has_flatpak_app) {
        Some(Browser::Flatpak(app)) => {
            spawn_detached(Command::new("flatpak").args(["run", app, &app_arg])).is_ok()
        }
        Some(Browser::Native(bin)) => spawn_detached(Command::new(bin).arg(app_arg)).is_ok(),
        None => false,
    }
}

const AI_CLIS: &[&str] = &["claude", "codex", "opencode", "gemini", "copilot"];
const TERMINALS: &[&str] = &["xdg-terminal-exec", "ghostty", "alacritty", "kitty", "foot"];

fn ai_command(in_path: impl Fn(&str) -> bool) -> Option<(&'static str, Vec<&'static str>)> {
    let cli = AI_CLIS.iter().copied().find(|c| in_path(c))?;
    let terminal = TERMINALS.iter().copied().find(|t| in_path(t))?;
    let mut argv = vec![terminal];
    match terminal {
        "ghostty" | "alacritty" => argv.push("-e"),
        "kitty" => argv.push("--"),
        _ => {}
    }
    argv.push(cli);
    match cli {
        "opencode" => argv.push("--prompt"),
        "gemini" | "copilot" => argv.push("-i"),
        _ => {}
    }
    Some((cli, argv))
}

/// Name of the AI command line tool that `open_ai_cli` would use.
pub fn ai_cli() -> Option<&'static str> {
    ai_command(in_path).map(|(cli, _)| cli)
}

pub fn open_ai_cli(prompt: &str) -> Result<(), String> {
    let (_, argv) = ai_command(in_path).ok_or("No AI command line tool found")?;
    spawn_detached(Command::new(argv[0]).args(&argv[1..]).arg(prompt))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn remote_input_mark_expires() {
        let mark = 10_000u64.to_ne_bytes();
        assert!(mark_is_recent(mark, 10_000));
        assert!(mark_is_recent(mark, 10_499));
        assert!(!mark_is_recent(mark, 10_500));
        // A mark from before a reboot can lie in the future.
        assert!(!mark_is_recent(mark, 9_999));
    }

    #[test]
    fn remote_input_mark_is_read_like_the_host_writes_it() {
        let dir = std::env::temp_dir().join(format!("trhub-mark-{}", std::process::id()));
        std::fs::create_dir_all(&dir).unwrap();
        let file = dir.join("tailremote-remote-input");

        assert!(mark_in(&dir).is_none());
        std::fs::write(&file, [1, 2, 3]).unwrap();
        assert!(mark_in(&dir).is_none());
        std::fs::write(&file, monotonic_ms().to_ne_bytes()).unwrap();
        assert!(mark_is_recent(mark_in(&dir).unwrap(), monotonic_ms()));

        let _ = std::fs::remove_dir_all(&dir);
    }

    #[test]
    fn guard_drops_pointer_presses_but_not_releases() {
        assert!(is_pointer_press(gdk::ffi::GDK_BUTTON_PRESS));
        assert!(is_pointer_press(gdk::ffi::GDK_TOUCH_BEGIN));
        assert!(!is_pointer_press(gdk::ffi::GDK_BUTTON_RELEASE));
        assert!(!is_pointer_press(gdk::ffi::GDK_MOTION_NOTIFY));
    }

    #[test]
    fn held_remote_key_stays_dropped_until_released() {
        const ENTER: u16 = 36;
        const SPACE: u16 = 65;
        let mark = 10_000u64.to_ne_bytes();
        let remote_at = |now| mark_is_recent(mark, now);
        let mut held = HeldKeys::default();

        assert!(!held.press(ENTER, remote_at(10_000)));
        // GTK repeats the held key after the mark has expired.
        assert!(!remote_at(10_600));
        assert!(!held.press(ENTER, remote_at(10_600)));
        assert!(!held.press(ENTER, remote_at(60_000)));
        // Other keys keep working for the person at the computer.
        assert!(held.press(SPACE, remote_at(10_600)));

        held.release(ENTER);
        assert!(held.press(ENTER, remote_at(10_700)));
    }

    #[test]
    fn missed_release_costs_one_tap_at_most() {
        let mut held = HeldKeys::default();
        assert!(!held.press(36, true));
        // The release went to another window while the Hub had no focus.
        assert!(!held.press(36, false));
        held.release(36);
        assert!(held.press(36, false));
    }

    #[test]
    fn local_key_held_during_remote_typing_is_dropped_only_from_then_on() {
        let mut held = HeldKeys::default();
        assert!(held.press(36, false));
        assert!(!held.press(36, true));
        assert!(!held.press(36, false));
        held.release(36);
        assert!(held.press(36, false));
    }

    #[test]
    fn host_command_replies() {
        assert_eq!(command_reply(true, b"[]\n").unwrap(), "[]");
        assert_eq!(command_reply(false, b"{\"error\":\"no MAC\"}").unwrap_err(), "no MAC");
        assert!(command_reply(true, b"Usage: tailremote").is_err());
        assert!(command_reply(false, b"").is_err());
    }

    #[test]
    fn unit_state_from_systemctl_output() {
        assert_eq!(parse_unit_state(true, "enabled\n"), UnitState::Enabled);
        assert_eq!(parse_unit_state(false, "disabled\n"), UnitState::Disabled);
        assert_eq!(parse_unit_state(false, "not-found\n"), UnitState::Unavailable);
        assert_eq!(parse_unit_state(false, ""), UnitState::Unavailable);
    }

    #[test]
    fn autostart_entry_starts_the_host_not_the_window() {
        let entry = autostart_entry(Path::new("/usr/bin/tailremote"));
        assert!(entry.contains("Exec=\"/usr/bin/tailremote\" up\n"));
        assert!(desktop_entry_enabled(&entry));
        assert!(!desktop_entry_enabled("[Desktop Entry]\nHidden=true\n"));
        assert!(!desktop_entry_enabled("X-GNOME-Autostart-enabled=false"));
    }

    #[test]
    fn browser_choice_follows_the_default_browser() {
        let installed = |list: &'static [&'static str]| move |c: &str| list.contains(&c);
        let none = |_: &str| false;

        assert_eq!(
            select_browser("brave-browser.desktop\n", installed(&["google-chrome", "brave"]), none),
            Some(Browser::Native("brave"))
        );
        assert_eq!(
            select_browser("firefox.desktop", installed(&["chromium"]), none),
            Some(Browser::Native("chromium"))
        );
        assert_eq!(
            select_browser("com.google.Chrome.desktop", installed(&["flatpak"]), |_| true),
            Some(Browser::Flatpak("com.google.Chrome"))
        );
        assert_eq!(select_browser("firefox.desktop", none, none), None);
    }

    #[test]
    fn ai_command_uses_each_tools_own_flags() {
        let (cli, argv) = ai_command(|c| c == "kitty" || c == "gemini").unwrap();
        assert_eq!(cli, "gemini");
        assert_eq!(argv, ["kitty", "--", "gemini", "-i"]);
        assert!(ai_command(|c| c == "claude").is_none());
    }
}
