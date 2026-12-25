//! The part of the `tailremote` command that deals with devices and updates.
//!
//! The hosts are three programs in three languages, but the Hub is the same everywhere. So each host
//! starts `tailremote-hub cli <command>` for these commands and passes its input and output on.

use crate::peer::{self, Call};
use crate::{host_request_sync, parse_semver, HostResponse};
use serde_json::{json, Value};
use std::io::Write;
use std::net::{TcpStream, ToSocketAddrs};
use std::process::Command;
use std::time::{Duration, Instant};

pub const ARGUMENT: &str = "cli";

const USAGE: &str = "\
Usage:
  tailremote devices                   List your computers and their TailRemote versions
  tailremote info [device]             Show version, address and displays of a computer
  tailremote connect <device>          Open the remote screen (--print: only print the address)
  tailremote ssh [user@]<device> [command...]
                                       Open a terminal or run a command there with the system's ssh
  tailremote update [device]           Install an update (--check: only look for one)

<device> is a name, a Tailscale address or an IP. Without a device, the command is about this computer.
Add --json to devices, info, connect or update for output that programs can read.
Exit codes: 0 done, 1 failed, 2 wrong usage. `ssh` returns the exit code of ssh.
";

const NOT_RUNNING: &str = if cfg!(target_os = "linux") {
    "TailRemote is not running. Run `systemctl --user start tailremote-host.service` first."
} else {
    "TailRemote is not running. Run `tailremote start` first."
};

/// Requests to other hosts expire after this time.
const ACCESS_WAIT: Duration = Duration::from_secs(90);

#[derive(Debug, PartialEq)]
enum Action {
    Help,
    Devices,
    Info { device: Option<String> },
    Connect { device: String, print: bool },
    Ssh { user: Option<String>, device: String, rest: Vec<String> },
    Update { device: Option<String>, check: bool },
}

fn parse(args: &[String]) -> Result<Action, String> {
    let (command, rest) = args.split_first().ok_or("Missing command.")?;
    if command == "ssh" {
        return parse_ssh(rest);
    }
    let mut names = Vec::new();
    let (mut print, mut check) = (false, false);
    for arg in rest {
        match (arg.as_str(), command.as_str()) {
            ("--help" | "-h", _) => return Ok(Action::Help),
            ("--json", _) => {}
            ("--print", "connect") => print = true,
            ("--check", "update") => check = true,
            (option, _) if option.starts_with('-') => return Err(format!("Unknown option: {option}")),
            _ => names.push(arg.clone()),
        }
    }
    let most = if command == "devices" { 0 } else { 1 };
    if let Some(extra) = names.get(most) {
        return Err(format!("Unexpected argument: {extra}. Put names with spaces in quotes."));
    }
    let device = names.pop().filter(|n| !n.trim().is_empty());
    match command.as_str() {
        "devices" => Ok(Action::Devices),
        "info" => Ok(Action::Info { device }),
        "connect" => Ok(Action::Connect { device: device.ok_or("Usage: tailremote connect <device>")?, print }),
        "update" => Ok(Action::Update { device, check }),
        other => Err(format!("Unknown command: {other}")),
    }
}

/// Everything after the device belongs to ssh, also what looks like an option of ours.
fn parse_ssh(rest: &[String]) -> Result<Action, String> {
    const USAGE: &str = "Usage: tailremote ssh [user@]<device> [command...]";
    let (target, rest) = rest.split_first().ok_or(USAGE)?;
    if target == "--help" || target == "-h" {
        return Ok(Action::Help);
    }
    let (user, device) = match target.rsplit_once('@') {
        Some((user, device)) => (Some(user.to_string()), device),
        None => (None, target.as_str()),
    };
    // ssh would read a leading dash as an option.
    if device.is_empty() || target.starts_with('-') || user.as_deref() == Some("") {
        return Err(USAGE.into());
    }
    let rest = rest.strip_prefix(&["--".to_string()]).unwrap_or(rest).to_vec();
    Ok(Action::Ssh { user, device: device.into(), rest })
}

/// A computer as Tailscale knows it.
#[derive(Clone, Debug, Default, PartialEq)]
struct Node {
    id: String,
    host_name: String,
    dns: String,
    os: String,
    ips: Vec<String>,
    route: Option<String>,
    online: bool,
    this_device: bool,
}

impl Node {
    fn from_json(raw: &Value, this_device: bool) -> Self {
        let text = |key: &str| raw[key].as_str().unwrap_or_default().to_string();
        let route = match (text("CurAddr"), text("Relay")) {
            _ if this_device || raw["Active"].as_bool() != Some(true) => None,
            (addr, _) if !addr.is_empty() => Some("direct".to_string()),
            (_, relay) if !relay.is_empty() => Some(format!("relay:{relay}")),
            _ => None,
        };
        Self {
            id: text("ID"),
            host_name: text("HostName"),
            dns: text("DNSName").trim_end_matches('.').to_ascii_lowercase(),
            os: text("OS").to_ascii_lowercase(),
            ips: raw["TailscaleIPs"].as_array().into_iter().flatten().filter_map(|ip| Some(ip.as_str()?.into())).collect(),
            route,
            online: this_device || raw["Online"].as_bool() == Some(true),
            this_device,
        }
    }

    fn label(&self) -> &str {
        self.dns.split('.').next().unwrap_or_default()
    }

    /// Tailscale calls some devices just "localhost".
    fn name(&self) -> &str {
        if self.host_name.is_empty() || self.host_name.eq_ignore_ascii_case("localhost") {
            self.label()
        } else {
            &self.host_name
        }
    }

    fn url(&self) -> String {
        format!("https://{}:7443", self.dns)
    }

    fn is_computer(&self) -> bool {
        !self.dns.is_empty() && matches!(self.os.as_str(), "windows" | "macos" | "linux")
    }

    fn is_called(&self, wanted: &str) -> bool {
        [self.name(), self.label(), &self.dns, &self.id].iter().any(|n| !n.is_empty() && n.eq_ignore_ascii_case(wanted))
            || self.ips.iter().any(|ip| ip == wanted)
    }

    /// The public status of TailRemote on this device, or `None` if it does not answer.
    fn status(&self) -> Option<Value> {
        let res = if self.this_device {
            host_request_sync("GET", "/api/status", None, 5000)
        } else {
            peer::request(&self.url(), &Call::get("/api/status", 5), None)
        };
        let status = body(&res);
        (res.ok && status["name"].is_string()).then_some(status)
    }
}

fn body(res: &HostResponse) -> Value {
    serde_json::from_str(&res.body).unwrap_or_default()
}

fn parse_tailnet(raw: &Value) -> Result<Vec<Node>, String> {
    match raw["BackendState"].as_str().unwrap_or_default() {
        "Running" => {}
        "NeedsLogin" | "NeedsMachineAuth" => return Err("Sign in to Tailscale first.".into()),
        "Starting" => return Err("Tailscale is still starting. Try again in a moment.".into()),
        _ => return Err("Tailscale is off. Turn it on first.".into()),
    }
    let mut nodes = vec![Node::from_json(&raw["Self"], true)];
    let mut peers: Vec<Node> =
        raw["Peer"].as_object().into_iter().flat_map(|m| m.values()).map(|p| Node::from_json(p, false)).collect();
    peers.sort_by_key(|n| (!n.online, n.name().to_lowercase()));
    nodes.append(&mut peers);
    Ok(nodes)
}

fn read_tailnet() -> Result<Vec<Node>, String> {
    let missing = || "Tailscale is not installed.".to_string();
    let bin = crate::find_tailscale_bin().ok_or_else(missing)?;
    let out = crate::run_hidden_command(&bin, &["status", "--json"]).map_err(|_| missing())?;
    let raw = serde_json::from_slice(&out.stdout).map_err(|_| "Tailscale does not answer.".to_string())?;
    parse_tailnet(&raw)
}

/// `https://box.tail1.ts.net:7443/` becomes `box.tail1.ts.net`.
fn plain_name(wanted: &str) -> &str {
    let name = wanted.trim();
    let Some(rest) = name.strip_prefix("https://") else {
        return name.trim_end_matches('.');
    };
    rest.split(['/', ':']).next().unwrap_or_default()
}

/// The one device in `matches`, or why there is none.
fn only_one(mut matches: Vec<Node>, wanted: &str) -> Result<Option<Node>, String> {
    if matches.len() > 1 {
        let list: Vec<&str> = matches.iter().map(|n| n.dns.as_str()).collect();
        return Err(format!("More than one device is called \"{wanted}\". Use one of these: {}", list.join(", ")));
    }
    Ok(matches.pop())
}

fn find_node(nodes: &[Node], wanted: &str) -> Result<Node, String> {
    let wanted = plain_name(wanted);
    let known = nodes.iter().filter(|n| n.is_called(wanted)).cloned().collect();
    if let Some(node) = only_one(known, wanted)? {
        return Ok(node);
    }
    // Maybe it is the name set in TailRemote, which only the device itself knows.
    let named = with_status(nodes.iter().filter(|n| n.is_computer() && n.online).cloned().collect())
        .into_iter()
        .filter(|(_, status)| status.as_ref().is_some_and(|s| s["name"].as_str().unwrap_or_default().eq_ignore_ascii_case(wanted)))
        .map(|(node, _)| node)
        .collect();
    only_one(named, wanted)?
        .ok_or_else(|| format!("No device is called \"{wanted}\". Run `tailremote devices` to see all names."))
}

/// Asks all devices at the same time.
fn with_status(nodes: Vec<Node>) -> Vec<(Node, Option<Value>)> {
    let running: Vec<_> = nodes
        .into_iter()
        .map(|node| {
            std::thread::spawn(move || {
                let status = if node.online { node.status() } else { None };
                (node, status)
            })
        })
        .collect();
    running.into_iter().filter_map(|t| t.join().ok()).collect()
}

/// The newest of `candidates` that is newer than `current`.
fn newer<'a>(current: &str, candidates: impl IntoIterator<Item = &'a str>) -> Option<&'a str> {
    let current = parse_semver(current)?;
    candidates.into_iter().filter(|c| parse_semver(c) > Some(current)).max_by_key(|c| parse_semver(c))
}

/// What the commands say about one device. The keys are the same on every system.
fn describe(node: &Node, status: Option<&Value>) -> Value {
    let status = status.unwrap_or(&Value::Null);
    let text = |v: &Value| v.as_str().filter(|s| !s.is_empty()).map(str::to_string);
    let version = text(&status["update"]["current"]);
    // Its own update check may be hours old, so the version here counts too.
    let known = [status["update"]["available"].as_str().unwrap_or_default(), env!("CARGO_PKG_VERSION")];
    let displays: Vec<Value> = status["displays"]
        .as_array()
        .into_iter()
        .flatten()
        .map(|d| {
            json!({
                "name": d["name"], "width": d["width"], "height": d["height"], "refreshRate": d["refreshRate"],
                "primary": d["primary"] == true, "virtual": d["isVirtual"] == true,
            })
        })
        .collect();
    json!({
        "name": text(&status["name"]).unwrap_or_else(|| node.name().into()),
        "os": node.os,
        "thisDevice": node.this_device,
        "online": node.online,
        "tailremote": status.is_object(),
        "version": version,
        "availableVersion": version.as_deref().and_then(|v| newer(v, known)),
        "url": if node.dns.is_empty() { None } else { Some(node.url()) },
        "dns": node.dns,
        "ips": node.ips,
        "route": node.route,
        "problem": text(&status["networkError"]),
        "connections": status["connections"],
        "displays": displays,
    })
}

/// "online", "offline", or that only TailRemote does not answer.
fn state_label(device: &Value) -> &'static str {
    match (device["online"] == true, device["tailremote"] == true) {
        (true, true) => "online",
        (true, false) => "no answer",
        (false, _) => "offline",
    }
}

fn version_label(device: &Value) -> String {
    match (device["version"].as_str(), device["availableVersion"].as_str()) {
        (Some(v), Some(new)) => format!("{v} ({new} available)"),
        (Some(v), None) => v.into(),
        _ => "-".into(),
    }
}

fn table(rows: &[Vec<String>]) -> String {
    let columns = rows.first().map_or(0, Vec::len);
    let width = |c: usize| rows.iter().map(|r| r[c].chars().count()).max().unwrap_or(0);
    let widths: Vec<usize> = (0..columns).map(width).collect();
    let line = |row: &Vec<String>| {
        let cells: Vec<String> = row.iter().zip(&widths).map(|(cell, w)| format!("{cell:<w$}")).collect();
        cells.join("  ").trim_end().to_string() + "\n"
    };
    rows.iter().map(line).collect()
}

fn devices_text(devices: &[Value]) -> String {
    let mut rows = vec![["NAME", "SYSTEM", "STATE", "VERSION", "ADDRESS"].map(String::from).to_vec()];
    for d in devices {
        let name = d["name"].as_str().unwrap_or_default();
        rows.push(vec![
            if d["thisDevice"] == true { format!("{name} (this computer)") } else { name.into() },
            d["os"].as_str().unwrap_or_default().into(),
            state_label(d).into(),
            version_label(d),
            d["url"].as_str().unwrap_or("-").into(),
        ]);
    }
    table(&rows)
}

fn info_text(device: &Value) -> String {
    let text = |key: &str| device[key].as_str().unwrap_or("-").to_string();
    let mut lines = vec![
        format!("Device:   {}", text("name")),
        format!("System:   {}", text("os")),
        format!("State:    {}", state_label(device)),
        format!("Version:  {}", version_label(device)),
        format!("Address:  {}", text("url")),
    ];
    if let Some(ip) = device["ips"][0].as_str() {
        lines.push(format!("IP:       {ip}"));
    }
    if let Some(route) = device["route"].as_str() {
        lines.push(format!("Route:    {route}"));
    }
    for (i, d) in device["displays"].as_array().into_iter().flatten().enumerate() {
        let label = if i == 0 { "Displays:" } else { "" };
        let extra = [("primary", "primary"), ("virtual", "virtual")];
        let extra: String = extra.iter().filter(|(k, _)| d[k] == true).map(|(_, v)| format!(", {v}")).collect();
        lines.push(format!("{label:<9} {} ({}x{}{extra})", d["name"].as_str().unwrap_or("Display"), d["width"], d["height"]));
    }
    if let Some(problem) = device["problem"].as_str() {
        lines.push(format!("Problem:  {problem}"));
    }
    lines.join("\n") + "\n"
}

/// What a command prints: text for people and JSON for programs.
struct Report {
    json: Value,
    text: String,
}

fn devices() -> Result<Report, String> {
    let nodes = read_tailnet()?.into_iter().filter(Node::is_computer).collect();
    let list: Vec<Value> = with_status(nodes).iter().map(|(n, s)| describe(n, s.as_ref())).collect();
    Ok(Report { text: devices_text(&list), json: json!({ "devices": list }) })
}

fn info(device: Option<&str>) -> Result<Report, String> {
    let nodes = read_tailnet();
    let node = match device {
        Some(wanted) => find_node(&nodes?, wanted)?,
        // This computer can also share without Tailscale.
        None => nodes.ok().and_then(|n| n.into_iter().next()).unwrap_or_else(|| Node {
            os: std::env::consts::OS.into(),
            online: true,
            this_device: true,
            ..Node::default()
        }),
    };
    let status = if node.online { node.status() } else { None };
    if node.this_device && status.is_none() {
        return Err(NOT_RUNNING.into());
    }
    let json = describe(&node, status.as_ref());
    Ok(Report { text: info_text(&json), json })
}

/// Finds a device that can be reached right now.
fn reachable(wanted: &str) -> Result<Node, String> {
    let node = find_node(&read_tailnet()?, wanted)?;
    if !node.online {
        return Err(format!("{0} is offline. Try `tailremote wake {1}`.", node.name(), node.label()));
    }
    Ok(node)
}

fn no_answer(node: &Node) -> String {
    if node.this_device {
        return NOT_RUNNING.into();
    }
    format!("{} is online, but TailRemote does not answer there. Install or start it on that computer.", node.name())
}

fn connect(wanted: &str, print: bool) -> Result<Report, String> {
    let node = reachable(wanted)?;
    node.status().ok_or_else(|| no_answer(&node))?;
    let url = node.url();
    if !print {
        open_viewer(&node, &url)?;
    }
    Ok(Report {
        text: if print { format!("{url}\n") } else { format!("Opened {url}\n") },
        json: json!({ "name": node.name(), "url": url, "opened": !print }),
    })
}

fn open_viewer(node: &Node, url: &str) -> Result<(), String> {
    // The macOS host brings an open viewer window to the front instead of opening a second one.
    if cfg!(target_os = "macos") {
        let request = json!({ "id": node.id, "name": node.name() }).to_string();
        if host_request_sync("POST", "/api/peers/open", Some(&request), 8000).ok {
            return Ok(());
        }
    }
    crate::open_url_sync(url, true)
}

fn ssh(user: Option<&str>, device: &str, rest: &[String]) -> Result<i32, String> {
    let node = reachable(device)?;
    let target = match user {
        Some(user) => format!("{user}@{}", node.dns),
        None => node.dns.clone(),
    };
    let status = Command::new("ssh").arg(target).args(rest).status().map_err(|e| match e.kind() {
        std::io::ErrorKind::NotFound => "The `ssh` command is not installed on this computer.".to_string(),
        _ => format!("Could not start ssh: {e}"),
    })?;
    // ssh uses 255 for its own errors, and has already said what is wrong.
    if status.code() == Some(255) && !accepts_ssh(&node) {
        let how = match node.os.as_str() {
            "windows" => "install the optional Windows feature \"OpenSSH Server\" and start its service",
            "macos" => "turn on Remote Login under System Settings > General > Sharing",
            _ => "install an SSH server or run `sudo tailscale set --ssh`",
        };
        eprintln!("{} does not accept SSH yet. On that computer, {how}.", node.name());
    }
    Ok(status.code().unwrap_or(1))
}

fn accepts_ssh(node: &Node) -> bool {
    let address = (node.dns.as_str(), 22).to_socket_addrs().ok().and_then(|mut found| found.next());
    address.is_some_and(|a| TcpStream::connect_timeout(&a, Duration::from_secs(3)).is_ok())
}

/// The version another host or this one runs, and the one it can update to.
#[derive(Debug, PartialEq)]
struct Versions {
    current: String,
    available: Option<String>,
}

impl Versions {
    fn read(update: &Value) -> Self {
        let current = update["current"].as_str().unwrap_or_default();
        let available = newer(current, update["available"].as_str());
        Self { current: current.into(), available: available.map(Into::into) }
    }
}

fn message(res: &HostResponse, fallback: &str) -> String {
    let error = body(res)["error"].as_str().map(str::to_string).or_else(|| res.error.clone());
    error.filter(|e| !e.trim().is_empty()).unwrap_or_else(|| fallback.into())
}

/// How to reach the host that is to be updated.
struct Host {
    node: Option<Node>,
    viewer_key: String,
}

impl Host {
    fn post(&self, path: &str, seconds: u32) -> HostResponse {
        const BODY: &str = r#"{"manual":true}"#;
        match &self.node {
            Some(node) => peer::request(&node.url(), &Call::post(path, BODY, seconds), Some(&self.viewer_key)),
            // Without "manual" the host updates in the background instead of showing the setup window.
            None => {
                let body = if path.ends_with("check") { BODY } else { "{}" };
                host_request_sync("POST", path, Some(body), u64::from(seconds) * 1000)
            }
        }
    }

    fn role(&self, res: &HostResponse) -> Result<String, String> {
        body(res)["role"].as_str().map(Into::into).ok_or_else(|| message(res, "The device did not answer."))
    }

    /// Asks another host for full control, like the viewer page does.
    fn request_access(&self, node: &Node) -> Result<(), String> {
        let first = self.post("/api/access/request", 6);
        // Hosts from before viewer access answer 404 and let every tailnet device update them.
        if first.status == 404 {
            return Ok(());
        }
        let mut role = self.role(&first)?;
        if role == "ask" {
            eprintln!(
                "{} has to allow this first: open Access in TailRemote there and accept request {}. Waiting...",
                node.name(),
                body(&first)["id"]
            );
        }
        let end = Instant::now() + ACCESS_WAIT;
        while role == "ask" && Instant::now() < end {
            std::thread::sleep(Duration::from_secs(2));
            let call = Call::get("/api/access/request", 6);
            role = self.role(&peer::request(&node.url(), &call, Some(&self.viewer_key)))?;
        }
        match role.as_str() {
            "control" => Ok(()),
            "ask" => Err(format!("Nobody accepted the request on {}.", node.name())),
            "view" => Err(format!("This computer may only watch {}. Updating needs full control.", node.name())),
            _ => Err(format!("{} did not allow this.", node.name())),
        }
    }
}

fn viewer_key() -> Result<String, String> {
    let mut bytes = [0u8; 16];
    getrandom::fill(&mut bytes).map_err(|e| e.to_string())?;
    Ok(bytes.iter().map(|b| format!("{b:02x}")).collect())
}

/// Looks for an update without changing anything.
fn check_versions(node: Option<&Node>) -> Result<Versions, String> {
    if let Some(node) = node {
        // Asking the host to check needs access. Its own regular check is good enough here.
        let status = node.status().ok_or_else(|| no_answer(node))?;
        let info = describe(node, Some(&status));
        let text = |key: &str| info[key].as_str().map(str::to_string);
        return Ok(Versions { current: text("version").unwrap_or_default(), available: text("availableVersion") });
    }
    let res = host_request_sync("POST", "/api/update/check", Some(r#"{"manual":true}"#), 20_000);
    if res.ok && body(&res)["ok"] != false {
        return Ok(Versions::read(&body(&res)["update"]));
    }
    // The host is off, or it is the Linux host, which has no such request.
    if res.status != 0 && res.status != 404 {
        return Err(message(&res, "Could not check for updates."));
    }
    let latest = crate::github_update(None);
    match latest.error {
        Some(error) => Err(error),
        None => Ok(Versions { current: latest.current_version, available: latest.available }),
    }
}

fn update(device: Option<&str>, check: bool) -> Result<Report, String> {
    let node = match device {
        Some(wanted) => Some(reachable(wanted)?).filter(|n| !n.this_device),
        None => None,
    };
    let name = node.as_ref().map_or("This computer", |n| n.name()).to_string();
    let mut versions = check_versions(node.as_ref())?;
    let mut started = false;
    let mut confirm = false;
    if !check {
        let host = Host { node, viewer_key: viewer_key()? };
        if let Some(node) = &host.node {
            host.request_access(node)?;
            let res = host.post("/api/update/check", 25);
            if res.ok {
                versions = Versions::read(&body(&res)["update"]);
            } else if res.status != 404 {
                return Err(message(&res, "Could not check for updates."));
            }
        }
        if versions.available.is_some() {
            let res = host.post("/api/update/install", 25);
            if !res.ok {
                let fallback = if res.status == 0 && host.node.is_none() { NOT_RUNNING } else { "Could not start the update." };
                return Err(if res.status == 0 { fallback.into() } else { message(&res, fallback) });
            }
            started = true;
            // The Linux host opens a terminal, because installing the package needs a password.
            confirm = body(&res)["launched"].is_boolean();
        }
    }
    let Versions { current, available } = versions;
    let text = match &available {
        None => format!("{name} is up to date ({current}).\n"),
        Some(new) if !started => format!("{name} can update from {current} to {new}.\n"),
        Some(new) if confirm => format!("Updating {name} from {current} to {new}. Confirm it in the terminal window there.\n"),
        Some(new) => format!("Updating {name} from {current} to {new}. `tailremote info` shows the version once it is done.\n"),
    };
    Ok(Report {
        text,
        json: json!({
            "name": name, "version": current, "availableVersion": available,
            "started": started, "needsConfirmation": confirm,
        }),
    })
}

/// Prints without failing if nobody reads the output any more, as in `tailremote devices | head -1`.
fn print(text: &str) {
    let mut out = std::io::stdout();
    let _ = out.write_all(text.as_bytes()).and_then(|()| out.flush());
}

fn fail(message: &str, code: i32, as_json: bool) -> i32 {
    if as_json {
        print(&format!("{}\n", json!({ "error": message })));
    } else {
        eprintln!("Error: {message}");
    }
    code
}

/// Runs one command and returns the exit code.
pub fn run(args: &[String]) -> i32 {
    #[cfg(target_os = "windows")]
    windows::prepare_output();

    let as_json = args.first().is_some_and(|c| c != "ssh") && args.iter().any(|a| a == "--json");
    let action = match parse(args) {
        Ok(action) => action,
        Err(message) => return fail(&message, 2, as_json),
    };
    let report = match &action {
        Action::Help => {
            print(USAGE);
            return 0;
        }
        Action::Ssh { user, device, rest } => {
            return ssh(user.as_deref(), device, rest).unwrap_or_else(|e| fail(&e, 1, false));
        }
        Action::Devices => devices(),
        Action::Info { device } => info(device.as_deref()),
        Action::Connect { device, print } => connect(device, *print),
        Action::Update { device, check } => update(device.as_deref(), *check),
    };
    match report {
        Ok(report) if as_json => print(&format!("{:#}\n", report.json)),
        Ok(report) => print(&report.text),
        Err(message) => return fail(&message, 1, as_json),
    }
    0
}

#[cfg(target_os = "windows")]
mod windows {
    use std::ffi::c_void;

    #[link(name = "kernel32")]
    extern "system" {
        fn AttachConsole(process: u32) -> i32;
        fn GetStdHandle(which: u32) -> *mut c_void;
        fn SetStdHandle(which: u32, handle: *mut c_void) -> i32;
        fn SetHandleInformation(handle: *mut c_void, mask: u32, flags: u32) -> i32;
    }

    const PARENT: u32 = u32::MAX;
    const HANDLE_FLAG_INHERIT: u32 = 1;
    /// Input, output, errors.
    const STREAMS: [u32; 3] = [-10i32 as u32, -11i32 as u32, -12i32 as u32];

    /// The Hub is a window program, so it joins the terminal of its parent by itself. Handles from the
    /// parent stay, because they may lead to a file or another program.
    pub fn prepare_output() {
        unsafe {
            let given = STREAMS.map(|which| GetStdHandle(which));
            AttachConsole(PARENT);
            for (which, handle) in STREAMS.into_iter().zip(given) {
                if !handle.is_null() && handle as isize != -1 {
                    SetStdHandle(which, handle);
                }
                // A browser that `connect` starts would otherwise keep the output open until it closes.
                SetHandleInformation(GetStdHandle(which), HANDLE_FLAG_INHERIT, 0);
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn args(line: &str) -> Vec<String> {
        line.split_whitespace().map(Into::into).collect()
    }

    fn tailnet() -> Value {
        json!({
            "BackendState": "Running",
            "Self": { "ID": "n0", "HostName": "Desk", "DNSName": "desk.tail1.ts.net.", "OS": "windows", "TailscaleIPs": ["100.64.0.1"] },
            "Peer": {
                "a": { "ID": "n1", "HostName": "Box", "DNSName": "box.tail1.ts.net.", "OS": "linux", "Online": true,
                       "Active": true, "CurAddr": "", "Relay": "fra", "TailscaleIPs": ["100.64.0.2", "fd7a::2"] },
                "b": { "ID": "n2", "HostName": "localhost", "DNSName": "phone.tail1.ts.net.", "OS": "android", "Online": true },
                "c": { "ID": "n3", "HostName": "Box", "DNSName": "box-1.tail1.ts.net.", "OS": "macOS", "Online": false },
            }
        })
    }

    #[test]
    fn commands_are_parsed() {
        assert_eq!(parse(&args("devices --json")), Ok(Action::Devices));
        assert_eq!(parse(&args("info")), Ok(Action::Info { device: None }));
        assert_eq!(parse(&args("connect box --print")), Ok(Action::Connect { device: "box".into(), print: true }));
        assert_eq!(parse(&args("update --check box")), Ok(Action::Update { device: Some("box".into()), check: true }));
        assert_eq!(parse(&args("info --help")), Ok(Action::Help));
        for bad in ["", "connect", "devices box", "info a b", "info --check", "nope"] {
            assert!(parse(&args(bad)).is_err(), "{bad}");
        }
    }

    #[test]
    fn ssh_gets_everything_after_the_device() {
        let ssh = |user: Option<&str>, rest: &str| {
            Ok(Action::Ssh { user: user.map(Into::into), device: "box".into(), rest: args(rest) })
        };
        assert_eq!(parse(&args("ssh box")), ssh(None, ""));
        assert_eq!(parse(&args("ssh me@box -p 22 ls --json")), ssh(Some("me"), "-p 22 ls --json"));
        assert_eq!(parse(&args("ssh box -- uptime")), ssh(None, "uptime"));
        for bad in ["ssh", "ssh -oProxyCommand=x", "ssh @box", "ssh me@", "ssh -l@box"] {
            assert!(parse(&args(bad)).is_err(), "{bad}");
        }
    }

    #[test]
    fn devices_are_found_by_every_name_they_have() {
        let nodes = parse_tailnet(&tailnet()).unwrap();
        for name in ["BOX-1", "box-1.tail1.ts.net", "https://box-1.tail1.ts.net:7443/", "n3"] {
            assert_eq!(find_node(&nodes, name).unwrap().id, "n3", "{name}");
        }
        assert_eq!(find_node(&nodes, "100.64.0.2").unwrap().id, "n1");
        assert_eq!(find_node(&nodes, "phone").unwrap().id, "n2");
        assert!(find_node(&nodes, "desk").unwrap().this_device);
        // Two devices share this name. Guessing could update the wrong one.
        assert!(find_node(&nodes, "Box").unwrap_err().contains("box-1.tail1.ts.net"));
    }

    #[test]
    fn tailnet_is_read_with_this_device_first() {
        let nodes = parse_tailnet(&tailnet()).unwrap();
        let ids: Vec<&str> = nodes.iter().filter(|n| n.is_computer()).map(|n| n.id.as_str()).collect();
        assert_eq!(ids, ["n0", "n1", "n3"]);
        assert_eq!(nodes[1].route.as_deref(), Some("relay:fra"));
        assert!(parse_tailnet(&json!({ "BackendState": "Stopped" })).unwrap_err().contains("off"));
    }

    #[test]
    fn only_newer_versions_are_offered() {
        assert_eq!(newer("2.6.6", ["2.6.5", "2.10.0", "2.7.0"]), Some("2.10.0"));
        assert_eq!(newer("2.6.6", ["", "2.6.6"]), None);
        assert_eq!(newer("", ["2.6.6"]), None);
        assert_eq!(Versions::read(&json!({ "current": "2.6.6", "available": "2.6.6" })).available, None);
    }

    #[test]
    fn output_has_no_link_that_grants_access() {
        let node = parse_tailnet(&tailnet()).unwrap().remove(1);
        let status = json!({
            "name": "My box", "connections": 1, "update": { "current": "0.1.0", "available": "0.2.0" },
            "direct": { "urls": ["http://192.168.1.2:7444/t/SECRET"], "token": "SECRET" },
            "displays": [{ "name": "DP-1", "width": 1920, "height": 1080, "primary": true }],
        });
        let device = describe(&node, Some(&status));
        assert!(!device.to_string().contains("SECRET"));
        assert_eq!(device["name"], "My box");
        assert_eq!(device["availableVersion"], env!("CARGO_PKG_VERSION"));
        let text = info_text(&device);
        assert!(text.contains("Displays: DP-1 (1920x1080, primary)"), "{text}");
        assert!(text.contains("Route:    relay:fra"), "{text}");
        assert_eq!(state_label(&describe(&node, None)), "no answer");
    }

    #[test]
    fn table_columns_line_up() {
        let rows = [["a", "bb"], ["long", "c"]].map(|r| r.map(String::from).to_vec());
        assert_eq!(table(&rows), "a     bb\nlong  c\n");
    }

    #[test]
    fn viewer_keys_are_valid_and_differ() {
        let key = viewer_key().unwrap();
        assert!(key.len() == 32 && key.bytes().all(|b| b.is_ascii_hexdigit()));
        assert_ne!(key, viewer_key().unwrap());
    }
}
