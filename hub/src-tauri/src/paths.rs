//! How other devices can be reached and how long an answer takes: through Tailscale and, if both
//! are in the same one, through the local network.
//!
//! The time is that of opening a TCP connection, which is one round trip on either path.

use serde::{Deserialize, Serialize};
use serde_json::Value;
use std::net::{IpAddr, Ipv4Addr, SocketAddr, TcpStream, ToSocketAddrs};
use std::time::{Duration, Instant};

const TAILSCALE_PORT: u16 = 7443;
const TIMEOUT: Duration = Duration::from_millis(1200);
/// The first connection also wakes the path up, so the best of a few counts.
const SAMPLES: usize = 3;
const MAX_TARGETS: usize = 64;
const MAX_LAN: usize = 4;

#[derive(Deserialize)]
pub struct Target {
    key: String,
    dns: String,
    #[serde(default)]
    lan: Vec<String>,
    #[serde(default)]
    port: u16,
}

#[derive(Serialize)]
struct Tailscale {
    ms: f64,
    /// `lan`, `direct` or `relay:<region>`. `None` while Tailscale does not say.
    route: Option<String>,
    /// The internet connection the device is behind. Two devices with the same one are in one place.
    site: Option<String>,
}

#[derive(Serialize)]
struct Lan {
    ip: Ipv4Addr,
    port: u16,
    ms: f64,
}

#[derive(Serialize)]
pub struct Paths {
    key: String,
    tailscale: Option<Tailscale>,
    lan: Option<Lan>,
}

/// The fastest of a few connections in milliseconds, or `None` if nothing answers.
fn connect_time(address: SocketAddr) -> Option<f64> {
    let mut best: Option<f64> = None;
    for _ in 0..SAMPLES {
        let started = Instant::now();
        if TcpStream::connect_timeout(&address, TIMEOUT).is_err() {
            break;
        }
        let ms = started.elapsed().as_secs_f64() * 1000.0;
        best = Some(best.map_or(ms, |b| b.min(ms)));
    }
    best
}

fn is_dns_name(name: &str) -> bool {
    !name.is_empty() && name.len() <= 253 && name.bytes().all(|b| b.is_ascii_alphanumeric() || b == b'-' || b == b'.')
}

fn tailscale_time(dns: &str) -> Option<f64> {
    if !is_dns_name(dns) {
        return None;
    }
    connect_time((dns, TAILSCALE_PORT).to_socket_addrs().ok()?.next()?)
}

/// The fastest address in the local network. Only private addresses are tried.
fn lan_time(target: &Target) -> Option<Lan> {
    if target.port < 1024 {
        return None;
    }
    let probes: Vec<_> = target
        .lan
        .iter()
        .filter_map(|ip| ip.parse::<Ipv4Addr>().ok())
        .filter(Ipv4Addr::is_private)
        .take(MAX_LAN)
        .map(|ip| {
            let port = target.port;
            std::thread::spawn(move || Some(Lan { ip, port, ms: connect_time((ip, port).into())? }))
        })
        .collect();
    probes.into_iter().filter_map(|p| p.join().ok().flatten()).min_by(|a, b| a.ms.total_cmp(&b.ms))
}

fn is_local(address: &str) -> bool {
    match address.parse::<SocketAddr>().map(|a| a.ip()) {
        Ok(IpAddr::V4(ip)) => ip.is_private() || ip.is_link_local(),
        // fc00::/7 and fe80::/10
        Ok(IpAddr::V6(ip)) => (ip.segments()[0] & 0xfe00) == 0xfc00 || (ip.segments()[0] & 0xffc0) == 0xfe80,
        Err(_) => false,
    }
}

/// A device in `tailscale status --json`.
fn find_node<'a>(status: &'a Value, dns: &str) -> Option<&'a Value> {
    status["Peer"].as_object()?.values().find(|node| {
        node["DNSName"].as_str().is_some_and(|name| name.trim_end_matches('.').eq_ignore_ascii_case(dns))
    })
}

/// The public address a device is reached at. With IPv6 every device has its own, so only the
/// network part (/64) counts. `None` in the local network and while a relay is used.
fn site(status: &Value, dns: &str) -> Option<String> {
    let address = find_node(status, dns)?["CurAddr"].as_str()?;
    if is_local(address) {
        return None;
    }
    Some(match address.parse::<SocketAddr>().ok()?.ip() {
        IpAddr::V4(ip) => ip.to_string(),
        IpAddr::V6(ip) => {
            let s = ip.segments();
            format!("{:x}:{:x}:{:x}:{:x}::/64", s[0], s[1], s[2], s[3])
        }
    })
}

/// How Tailscale itself reaches a device.
fn route(status: &Value, dns: &str) -> Option<String> {
    let node = find_node(status, dns)?;
    match (node["CurAddr"].as_str().unwrap_or_default(), node["Relay"].as_str().unwrap_or_default()) {
        ("", "") => None,
        ("", relay) => Some(format!("relay:{relay}")),
        (address, _) if is_local(address) => Some("lan".into()),
        _ => Some("direct".into()),
    }
}

fn tailscale_status() -> Value {
    crate::find_tailscale_bin()
        .and_then(|bin| crate::run_hidden_command(&bin, &["status", "--json"]).ok())
        .and_then(|out| serde_json::from_slice(&out.stdout).ok())
        .unwrap_or_default()
}

fn measure(targets: Vec<Target>) -> Vec<Paths> {
    let probes: Vec<_> = targets
        .into_iter()
        .take(MAX_TARGETS)
        .map(|target| {
            std::thread::spawn(move || {
                let dns = target.dns.clone();
                let tailscale = std::thread::spawn(move || tailscale_time(&dns));
                let lan = lan_time(&target);
                (target, tailscale.join().ok().flatten(), lan)
            })
        })
        .collect();
    let results: Vec<_> = probes.into_iter().filter_map(|p| p.join().ok()).collect();
    // Asked last: Tailscale only knows the way once there was traffic.
    let status = if results.iter().any(|(_, ms, _)| ms.is_some()) { tailscale_status() } else { Value::Null };
    results
        .into_iter()
        .map(|(target, ms, lan)| Paths {
            tailscale: ms.map(|ms| Tailscale { ms, route: route(&status, &target.dns), site: site(&status, &target.dns) }),
            lan,
            key: target.key,
        })
        .collect()
}

#[tauri::command]
pub async fn measure_paths(targets: Vec<Target>) -> Vec<Paths> {
    tauri::async_runtime::spawn_blocking(move || measure(targets)).await.unwrap_or_default()
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::json;
    use std::net::TcpListener;

    #[test]
    fn an_open_port_has_a_time_and_a_closed_one_has_none() {
        let listener = TcpListener::bind("127.0.0.1:0").unwrap();
        let address = listener.local_addr().unwrap();
        assert!(connect_time(address).is_some_and(|ms| ms < 1000.0));
        // Not the port from above: a process that another test starts can hold it open a little longer.
        assert_eq!(connect_time(([127, 0, 0, 1], 1).into()), None);
    }

    #[test]
    fn only_private_addresses_and_plain_names_are_tried() {
        let target = |ip: &str, port| Target { key: "a".into(), dns: String::new(), lan: vec![ip.into()], port };
        for (ip, port) in [("127.0.0.1", 7444), ("8.8.8.8", 7444), ("box", 7444), ("192.168.1.2", 80)] {
            assert!(lan_time(&target(ip, port)).is_none(), "{ip}:{port}");
        }
        assert!(is_dns_name("box.tail1.ts.net"));
        assert!(!is_dns_name("") && !is_dns_name("box:22") && !is_dns_name("a/b"));
    }

    #[test]
    fn the_route_says_how_tailscale_gets_there() {
        let status = json!({ "Peer": {
            "a": { "DNSName": "near.ts.net.", "CurAddr": "192.168.1.7:41641", "Relay": "fra" },
            "b": { "DNSName": "far.ts.net.", "CurAddr": "203.0.113.4:41641", "Relay": "fra" },
            "c": { "DNSName": "relayed.ts.net.", "CurAddr": "", "Relay": "fra" },
            "d": { "DNSName": "quiet.ts.net.", "CurAddr": "", "Relay": "" },
            "e": { "DNSName": "v6.ts.net.", "CurAddr": "[fe80::1]:41641", "Relay": "" },
        } });
        assert_eq!(route(&status, "near.ts.net").as_deref(), Some("lan"));
        assert_eq!(route(&status, "FAR.ts.net").as_deref(), Some("direct"));
        assert_eq!(route(&status, "relayed.ts.net").as_deref(), Some("relay:fra"));
        assert_eq!(route(&status, "quiet.ts.net"), None);
        assert_eq!(route(&status, "v6.ts.net").as_deref(), Some("lan"));
        assert_eq!(route(&status, "gone.ts.net"), None);
        assert_eq!(route(&Value::Null, "near.ts.net"), None);
    }

    #[test]
    fn devices_behind_the_same_connection_have_the_same_site() {
        let status = json!({ "Peer": {
            "a": { "DNSName": "a.ts.net.", "CurAddr": "203.0.113.4:41641" },
            "b": { "DNSName": "b.ts.net.", "CurAddr": "203.0.113.4:1025" },
            "c": { "DNSName": "c.ts.net.", "CurAddr": "[2001:db8:1:2::7]:41641" },
            "d": { "DNSName": "d.ts.net.", "CurAddr": "[2001:db8:1:2:9::8]:41641" },
            "e": { "DNSName": "near.ts.net.", "CurAddr": "192.168.1.7:41641" },
            "f": { "DNSName": "relayed.ts.net.", "CurAddr": "", "Relay": "fra" },
        } });
        assert_eq!(site(&status, "a.ts.net").as_deref(), Some("203.0.113.4"));
        assert_eq!(site(&status, "a.ts.net"), site(&status, "b.ts.net"));
        assert_eq!(site(&status, "c.ts.net").as_deref(), Some("2001:db8:1:2::/64"));
        assert_eq!(site(&status, "c.ts.net"), site(&status, "d.ts.net"));
        assert_eq!(site(&status, "near.ts.net"), None);
        assert_eq!(site(&status, "relayed.ts.net"), None);
    }
}
