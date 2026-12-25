//! macOS integration: host app lookup and launch, app-mode browser windows.

use crate::unix::is_executable;
use std::path::{Path, PathBuf};
use std::process::{Command, Stdio};

const HOST_BUNDLE_ID: &str = "com.reddawn.tailremote";

/// Host binary of the app this Hub ships in:
/// `TailRemote.app/Contents/Helpers/TailRemoteHub.app/Contents/MacOS/<hub>`.
fn host_for_hub(hub_exe: &Path) -> Option<PathBuf> {
    let helpers = hub_exe.ancestors().nth(4)?;
    if helpers.file_name()? != "Helpers" {
        return None;
    }
    Some(helpers.parent()?.join("MacOS/TailRemote"))
}

pub fn bundled_host() -> Option<PathBuf> {
    host_for_hub(&std::env::current_exe().ok()?).filter(|p| is_executable(p))
}

pub fn find_host() -> Option<PathBuf> {
    const APP_BINARY: &str = "Applications/TailRemote.app/Contents/MacOS/TailRemote";
    bundled_host().or_else(|| {
        [
            Some(Path::new("/").join(APP_BINARY)),
            std::env::var_os("HOME").map(|h| PathBuf::from(h).join(APP_BINARY)),
            Some("/opt/homebrew/bin/tailremote".into()),
        ]
        .into_iter()
        .flatten()
        .find(|p| is_executable(p))
    })
}

fn open(args: &[&str]) -> bool {
    Command::new("/usr/bin/open")
        .args(args)
        .stdin(Stdio::null())
        .output()
        .is_ok_and(|o| o.status.success())
}

/// Goes through LaunchServices so macOS ties the privacy permissions to the app.
pub fn start_host(host: &Path) -> Result<(), String> {
    let app = host
        .ancestors()
        .nth(3)
        .filter(|p| p.extension().is_some_and(|e| e == "app"))
        .and_then(Path::to_str);
    let started = match app {
        Some(app) => open(&[app]),
        None => open(&["-b", HOST_BUNDLE_ID]),
    };
    started
        .then_some(())
        .ok_or_else(|| "Could not start TailRemote".to_string())
}

/// Starts the Tailscale app if it is installed. Without it `tailscale up` has no backend.
pub fn start_tailscale_app() -> bool {
    open(&["-g", "-a", "Tailscale"])
}

/// File and content that start the Hub in the background at login.
pub fn alerts_autostart(hub: &Path) -> Option<(PathBuf, String)> {
    const LABEL: &str = "com.tailremote.hub.alerts";
    let exe = hub.to_str()?.replace('&', "&amp;").replace('<', "&lt;");
    let agent = format!(
        r#"<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>Label</key>
    <string>{LABEL}</string>
    <key>ProgramArguments</key>
    <array>
        <string>{exe}</string>
        <string>{}</string>
    </array>
    <key>RunAtLoad</key>
    <true/>
</dict>
</plist>
"#,
        crate::alerts::BACKGROUND_FLAG
    );
    let home = PathBuf::from(std::env::var_os("HOME")?);
    Some((home.join(format!("Library/LaunchAgents/{LABEL}.plist")), agent))
}

/// Browsers that support `--app=`, by bundle id and app name, in order of preference.
const BROWSERS: &[(&str, &str)] = &[
    ("com.google.Chrome", "Google Chrome"),
    ("com.google.Chrome.beta", "Google Chrome Beta"),
    ("com.google.Chrome.dev", "Google Chrome Dev"),
    ("com.google.Chrome.canary", "Google Chrome Canary"),
    ("com.microsoft.edgemac", "Microsoft Edge"),
    ("com.microsoft.edgemac.Beta", "Microsoft Edge Beta"),
    ("com.microsoft.edgemac.Dev", "Microsoft Edge Dev"),
    ("com.microsoft.edgemac.Canary", "Microsoft Edge Canary"),
    ("com.brave.Browser", "Brave Browser"),
    ("com.brave.Browser.beta", "Brave Browser Beta"),
    ("com.brave.Browser.nightly", "Brave Browser Nightly"),
    ("org.chromium.Chromium", "Chromium"),
    ("net.imput.helium", "Helium"),
    ("com.vivaldi.Vivaldi", "Vivaldi"),
    ("com.vivaldi.Vivaldi.snapshot", "Vivaldi Snapshot"),
];

fn default_browser_id(launch_services: &serde_json::Value) -> Option<&str> {
    launch_services
        .get("LSHandlers")?
        .as_array()?
        .iter()
        .find(|h| h.get("LSHandlerURLScheme").and_then(|v| v.as_str()) == Some("https"))?
        .get("LSHandlerRoleAll")?
        .as_str()
}

fn read_launch_services() -> Option<serde_json::Value> {
    let plist = PathBuf::from(std::env::var_os("HOME")?).join(
        "Library/Preferences/com.apple.LaunchServices/com.apple.launchservices.secure.plist",
    );
    let out = Command::new("/usr/bin/plutil")
        .args(["-convert", "json", "-o", "-"])
        .arg(plist)
        .output()
        .ok()?;
    serde_json::from_slice(&out.stdout).ok()
}

fn select_browser(
    default_id: Option<&str>,
    installed: impl Fn(&str) -> bool,
) -> Option<&'static str> {
    let preferred = BROWSERS
        .iter()
        .filter(|(id, _)| default_id.is_some_and(|d| d.eq_ignore_ascii_case(id)));
    preferred
        .chain(BROWSERS)
        .map(|(_, name)| *name)
        .find(|name| installed(name))
}

fn app_installed(name: &str) -> bool {
    let app = format!("Applications/{name}.app");
    Path::new("/").join(&app).is_dir()
        || std::env::var_os("HOME").is_some_and(|h| PathBuf::from(h).join(&app).is_dir())
}

/// Opens a viewer in its own window. Returns false if no suitable browser is installed.
pub fn open_app_window(url: &str) -> bool {
    let services = read_launch_services();
    let default_id = services.as_ref().and_then(default_browser_id);
    select_browser(default_id, app_installed)
        .is_some_and(|name| open(&["-na", name, "--args", &format!("--app={url}")]))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn host_is_found_from_inside_the_app_bundle() {
        assert_eq!(
            host_for_hub(Path::new(
                "/Applications/TailRemote.app/Contents/Helpers/TailRemoteHub.app/Contents/MacOS/TailRemoteHub"
            )),
            Some("/Applications/TailRemote.app/Contents/MacOS/TailRemote".into())
        );
        assert_eq!(
            host_for_hub(Path::new("/src/hub/src-tauri/target/release/tailremote-hub")),
            None
        );
    }

    #[test]
    fn browser_choice_follows_the_default_browser() {
        let services = serde_json::json!({ "LSHandlers": [
            { "LSHandlerURLScheme": "mailto", "LSHandlerRoleAll": "com.apple.mail" },
            { "LSHandlerURLScheme": "https", "LSHandlerRoleAll": "com.brave.browser" }
        ]});
        let id = default_browser_id(&services);
        assert_eq!(select_browser(id, |_| true), Some("Brave Browser"));
        assert_eq!(select_browser(id, |n| n == "Chromium"), Some("Chromium"));
        assert_eq!(select_browser(Some("com.apple.safari"), |_| true), Some("Google Chrome"));
        assert_eq!(select_browser(None, |_| false), None);
    }
}
