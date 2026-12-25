//! Process and single-instance helpers shared by macOS and Linux.

use std::fs::{File, OpenOptions, TryLockError};
use std::io::{Read, Write};
use std::os::unix::fs::{OpenOptionsExt, PermissionsExt};
use std::os::unix::net::{UnixListener, UnixStream};
use std::os::unix::process::CommandExt;
use std::path::{Path, PathBuf};
use std::process::{Command, Stdio};
use std::time::Duration;

const MAX_TOKEN_LEN: usize = 512;

/// Starts a program that outlives the Hub, without leaving a zombie behind.
pub fn spawn_detached(cmd: &mut Command) -> Result<(), String> {
    let mut child = cmd
        .stdin(Stdio::null())
        .stdout(Stdio::null())
        .stderr(Stdio::null())
        .process_group(0)
        .spawn()
        .map_err(|e| e.to_string())?;
    std::thread::spawn(move || {
        let _ = child.wait();
    });
    Ok(())
}

pub fn is_executable(path: &Path) -> bool {
    std::fs::metadata(path)
        .map(|m| m.is_file() && m.permissions().mode() & 0o111 != 0)
        .unwrap_or(false)
}

/// Holds the "only one Hub" lock and the socket later launches use to raise this one.
pub struct InstanceClaim {
    lock: Option<File>,
    listener: Option<UnixListener>,
}

fn instance_dir() -> Option<PathBuf> {
    #[cfg(target_os = "macos")]
    let dir = PathBuf::from(std::env::var_os("HOME")?)
        .join("Library/Application Support/TailRemote");
    #[cfg(not(target_os = "macos"))]
    let dir = PathBuf::from(std::env::var_os("XDG_RUNTIME_DIR")?);
    if !dir.is_absolute() {
        return None;
    }
    std::fs::create_dir_all(&dir).ok()?;
    Some(dir)
}

/// The launcher's activation token. Wayland compositors need it to raise a window.
fn activation_token() -> String {
    ["XDG_ACTIVATION_TOKEN", "DESKTOP_STARTUP_ID"]
        .iter()
        .find_map(|name| std::env::var(name).ok().filter(|v| !v.is_empty()))
        .unwrap_or_default()
}

fn clean_token(raw: &str) -> String {
    raw.chars()
        .filter(char::is_ascii_graphic)
        .take(MAX_TOKEN_LEN)
        .collect()
}

/// Returns `None` when another Hub is already running. With `show`, that Hub is asked to show its window.
pub fn claim_instance(show: bool) -> Option<InstanceClaim> {
    claim_in(instance_dir().as_deref(), show.then(activation_token).as_deref())
}

fn claim_in(dir: Option<&Path>, token: Option<&str>) -> Option<InstanceClaim> {
    let unmanaged = InstanceClaim {
        lock: None,
        listener: None,
    };
    let Some(dir) = dir else {
        return Some(unmanaged);
    };
    let Ok(lock) = OpenOptions::new()
        .create(true)
        .truncate(false)
        .write(true)
        .mode(0o600)
        .open(dir.join("tailremote-hub.lock"))
    else {
        return Some(unmanaged);
    };
    let socket = dir.join("tailremote-hub.sock");
    match lock.try_lock() {
        Ok(()) => {
            // Only the lock holder gets here, so a leftover socket is always stale.
            let _ = std::fs::remove_file(&socket);
            Some(InstanceClaim {
                lock: Some(lock),
                listener: UnixListener::bind(&socket).ok(),
            })
        }
        Err(TryLockError::WouldBlock) => {
            if let Some(token) = token {
                ask_running_instance(&socket, token);
            }
            None
        }
        Err(TryLockError::Error(_)) => Some(unmanaged),
    }
}

fn ask_running_instance(socket: &Path, token: &str) {
    // The other Hub may still be between taking the lock and opening its socket.
    for _ in 0..20 {
        if let Ok(mut stream) = UnixStream::connect(socket) {
            let _ = stream.write_all(clean_token(token).as_bytes());
            return;
        }
        std::thread::sleep(Duration::from_millis(100));
    }
}

impl InstanceClaim {
    /// Keeps the claim until the process exits and calls `on_show` for every later launch.
    pub fn listen(self, on_show: impl Fn(String) + Send + 'static) {
        std::mem::forget(self.lock);
        let Some(listener) = self.listener else {
            return;
        };
        std::thread::spawn(move || {
            for stream in listener.incoming().flatten() {
                let _ = stream.set_read_timeout(Some(Duration::from_millis(500)));
                let mut raw = String::new();
                let _ = stream.take(MAX_TOKEN_LEN as u64).read_to_string(&mut raw);
                on_show(clean_token(&raw));
            }
        });
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::sync::mpsc;

    #[test]
    fn second_launch_raises_the_first() {
        let dir = std::env::temp_dir().join(format!("trhub-{}", std::process::id()));
        std::fs::create_dir_all(&dir).unwrap();

        let first = claim_in(Some(&dir), None).expect("first launch owns the claim");
        let (tx, rx) = mpsc::channel();
        first.listen(move |token| tx.send(token).unwrap());

        assert!(claim_in(Some(&dir), None).is_none());
        assert!(claim_in(Some(&dir), Some("token-1\n")).is_none());
        assert_eq!(rx.recv_timeout(Duration::from_secs(5)).unwrap(), "token-1");

        let _ = std::fs::remove_dir_all(&dir);
    }

    #[test]
    fn missing_runtime_dir_still_starts() {
        assert!(claim_in(None, None).is_some());
    }

    #[test]
    fn tokens_are_reduced_to_printable_ascii() {
        assert_eq!(clean_token("a b\0c\n\u{e9}"), "abc");
        assert_eq!(clean_token(&"x".repeat(2000)).len(), MAX_TOKEN_LEN);
    }
}
