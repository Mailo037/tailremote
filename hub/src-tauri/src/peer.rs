//! Requests to TailRemote on the user's other devices: which version they run, updating them, and
//! turning them off.
//!
//! The system's curl makes the request, so the Hub needs no TLS library of its own.

use crate::HostResponse;
use std::io::Write;
use std::process::{Command, Stdio};

const MAX_BODY: usize = 1024 * 1024;

/// One request. A body makes it a POST.
pub struct Call {
    path: String,
    body: Option<String>,
    seconds: u32,
}

impl Call {
    pub fn get(path: impl Into<String>, seconds: u32) -> Self {
        Self { path: path.into(), body: None, seconds }
    }

    pub fn post(path: impl Into<String>, body: impl Into<String>, seconds: u32) -> Self {
        Self { path: path.into(), body: Some(body.into()), seconds }
    }
}

/// Everything the page may ask another host.
fn page_call(action: &str) -> Option<Call> {
    let post = |path: &str, seconds| Some(Call::post(path, r#"{"manual":true}"#, seconds));
    match action {
        "status" => Some(Call::get("/api/status", 5)),
        // The device measures first.
        "paths" => Some(Call::get("/api/paths", 12)),
        "access" => post("/api/access/request", 6),
        "check" => post("/api/update/check", 25),
        "install" => post("/api/update/install", 25),
        "sleep" => Some(Call::post("/api/power", r#"{"action":"sleep"}"#, 10)),
        "shutdown" => Some(Call::post("/api/power", r#"{"action":"shutdown"}"#, 10)),
        "shutdown-force" => Some(Call::post("/api/power", r#"{"action":"shutdown","force":true}"#, 10)),
        _ => None,
    }
}

/// `https://name:7443/` becomes `https://name:7443`. Anything but a plain https origin is refused.
fn https_origin(url: &str) -> Option<String> {
    let authority = url.trim().strip_prefix("https://")?;
    let authority = authority.strip_suffix('/').unwrap_or(authority);
    let (host, port) = authority.split_once(':').unwrap_or((authority, "443"));
    let host_ok = !host.is_empty()
        && host.len() <= 253
        && !host.starts_with(['-', '.'])
        && host.bytes().all(|b| b.is_ascii_alphanumeric() || b == b'-' || b == b'.');
    let port_ok = port.parse::<u16>().is_ok_and(|p| p > 0) && port.bytes().all(|b| b.is_ascii_digit());
    (host_ok && port_ok).then(|| format!("https://{}", authority.to_ascii_lowercase()))
}

fn is_viewer_key(key: &str) -> bool {
    key.len() == 32 && key.bytes().all(|b| matches!(b, b'0'..=b'9' | b'a'..=b'f'))
}

/// A quoted value in a curl config. A line break would start a new option.
fn quoted(value: &str) -> Option<String> {
    (!value.contains(['\n', '\r', '\0'])).then(|| format!("\"{}\"", value.replace('\\', "\\\\").replace('"', "\\\"")))
}

/// The request as a curl config. It goes through stdin, so neither the viewer key nor a code is in
/// a process list.
fn curl_config(origin: &str, call: &Call, viewer_key: Option<&str>) -> Option<String> {
    let seconds = call.seconds;
    let mut lines = vec![
        "silent".to_string(),
        "show-error".to_string(),
        "proto = \"=https\"".to_string(),
        "connect-timeout = 4".to_string(),
        format!("max-time = {seconds}"),
        format!("max-filesize = {MAX_BODY}"),
        "write-out = \"\\n%{http_code}\"".to_string(),
        format!("url = {}", quoted(&format!("{origin}{}", call.path))?),
    ];
    if cfg!(target_os = "windows") {
        lines.push("ssl-revoke-best-effort".to_string());
    }
    if let Some(key) = viewer_key {
        if !is_viewer_key(key) {
            return None;
        }
        lines.push(format!("header = \"X-TailRemote-Viewer: {key}\""));
    }
    if let Some(body) = &call.body {
        lines.push(format!("header = \"Origin: {origin}\""));
        lines.push("header = \"Content-Type: application/json\"".to_string());
        lines.push(format!("data-raw = {}", quoted(body)?));
    }
    Some(lines.join("\n") + "\n")
}

/// Splits what curl printed into the body and the status code on the last line.
fn split_output(raw: &str) -> Option<(String, u16)> {
    let (body, code) = raw.rsplit_once('\n')?;
    Some((body.to_string(), code.trim().parse().ok()?))
}

pub fn failure(error: String) -> HostResponse {
    HostResponse { ok: false, status: 0, body: String::new(), discovery_complete: None, error: Some(error) }
}

fn run_curl(config: &str) -> Result<(String, u16), String> {
    #[cfg(target_os = "windows")]
    let mut cmd = {
        use std::os::windows::process::CommandExt;
        let root = std::env::var("SystemRoot").unwrap_or_else(|_| r"C:\Windows".into());
        let mut cmd = Command::new(format!(r"{root}\System32\curl.exe"));
        cmd.creation_flags(crate::CREATE_NO_WINDOW);
        cmd
    };
    #[cfg(not(target_os = "windows"))]
    let mut cmd = Command::new("curl");

    // -q first: the user's own curl config must not change these requests.
    let mut child = cmd
        .args(["-q", "--config", "-"])
        .stdin(Stdio::piped())
        .stdout(Stdio::piped())
        .stderr(Stdio::piped())
        .spawn()
        .map_err(|e| format!("curl: {e}"))?;
    if let Some(mut stdin) = child.stdin.take() {
        stdin.write_all(config.as_bytes()).map_err(|e| e.to_string())?;
    }
    let out = child.wait_with_output().map_err(|e| e.to_string())?;
    if !out.status.success() {
        return Err(String::from_utf8_lossy(&out.stderr).trim().to_string());
    }
    split_output(&String::from_utf8_lossy(&out.stdout)).ok_or_else(|| "Unexpected answer".into())
}

/// Asks another host and waits for the answer.
pub fn request(url: &str, call: &Call, viewer_key: Option<&str>) -> HostResponse {
    let Some(origin) = https_origin(url) else {
        return failure("Invalid device address".into());
    };
    let Some(config) = curl_config(&origin, call, viewer_key) else {
        return failure("Invalid request".into());
    };
    match run_curl(&config) {
        Ok((body, status)) => HostResponse {
            ok: (200..300).contains(&status),
            status,
            body,
            discovery_complete: None,
            error: None,
        },
        Err(e) => failure(e),
    }
}

#[tauri::command]
pub async fn peer_request(url: String, action: String, viewer_key: Option<String>) -> HostResponse {
    tauri::async_runtime::spawn_blocking(move || match page_call(&action) {
        Some(call) => request(&url, &call, viewer_key.as_deref()),
        None => failure("Invalid request".into()),
    })
    .await
    .unwrap_or_else(|e| failure(e.to_string()))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn only_plain_https_origins_are_accepted() {
        assert_eq!(https_origin("https://Box.tail1.ts.net:7443/").as_deref(), Some("https://box.tail1.ts.net:7443"));
        assert_eq!(https_origin("https://box.example").as_deref(), Some("https://box.example"));
        for bad in [
            "http://box.ts.net:7443",
            "https://",
            "https://box.ts.net:0",
            "https://box.ts.net:99999",
            "https://user@box.ts.net",
            "https://box.ts.net/path",
            "https://box.ts.net\"\noutput = \"x",
            "https://-box.ts.net",
        ] {
            assert_eq!(https_origin(bad), None, "{bad}");
        }
    }

    #[test]
    fn requests_are_limited_to_known_actions_and_valid_keys() {
        let key = "0123456789abcdef".repeat(2);
        let origin = "https://box.ts.net:7443";
        let status = curl_config(origin, &page_call("status").unwrap(), None).unwrap();
        assert!(status.contains("url = \"https://box.ts.net:7443/api/status\""));
        assert!(!status.contains("data-raw"));
        let call = page_call("install").unwrap();
        let install = curl_config(origin, &call, Some(&key)).unwrap();
        assert!(install.contains("header = \"Origin: https://box.ts.net:7443\""));
        assert!(install.contains(&format!("X-TailRemote-Viewer: {key}")));
        assert!(page_call("../settings").is_none());
        let shutdown = curl_config(origin, &page_call("shutdown").unwrap(), Some(&key)).unwrap();
        assert!(shutdown.contains("url = \"https://box.ts.net:7443/api/power\""));
        assert!(shutdown.contains(r#"data-raw = "{\"action\":\"shutdown\"}""#));
        for (action, forced) in [("sleep", false), ("shutdown", false), ("shutdown-force", true)] {
            assert_eq!(page_call(action).unwrap().body.unwrap().contains("force"), forced, "{action}");
        }
        assert!(curl_config(origin, &call, Some("x\"\nurl = \"")).is_none());
    }

    #[test]
    fn a_code_cannot_leave_its_place_in_the_config() {
        let code = r#"p"w\d"#;
        let body = serde_json::json!({ "code": code }).to_string();
        let config = curl_config("https://box.ts.net", &Call::post("/api/uac", &*body, 5), None).unwrap();
        let line = config.lines().find_map(|l| l.strip_prefix("data-raw = \"")).unwrap();
        let sent = line.strip_suffix('"').unwrap().replace("\\\"", "\"").replace("\\\\", "\\");
        assert_eq!(serde_json::from_str::<serde_json::Value>(&sent).unwrap()["code"], code);
        assert!(curl_config("https://box.ts.net", &Call::post("/", "a\nurl = b", 5), None).is_none());
    }

    #[test]
    fn status_code_is_read_from_the_last_line() {
        assert_eq!(split_output("{\"a\":1}\n200"), Some(("{\"a\":1}".into(), 200)));
        assert_eq!(split_output("a\nb\n403"), Some(("a\nb".into(), 403)));
        assert_eq!(split_output("nothing"), None);
    }

    /// The generated config must be one the installed curl understands.
    #[test]
    fn curl_accepts_the_config() {
        let config = curl_config("https://127.0.0.1:9", &page_call("check").unwrap(), Some(&"ab".repeat(16))).unwrap();
        let err = run_curl(&config).unwrap_err();
        assert!(err.contains("curl: (7)") || err.contains("curl: (28)"), "{err}");
        assert!(!err.to_lowercase().contains("warning"), "{err}");
    }
}
