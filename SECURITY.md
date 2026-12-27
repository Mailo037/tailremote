# Security Policy

> **Note:** This is an unofficial fork of [TailRemote by Lewis Orton](https://github.com/LewisOrton/tailremote). Please do not report problems that only affect this fork to the original project.

## Security Model

TailRemote is designed around peer-to-peer, end-to-end encrypted remote access:

- **Tailscale mode (default)**: All signaling and media run directly over your private Tailscale WireGuard tailnet via Tailscale Serve HTTPS (`7443`) and WebRTC DTLS/SRTP, with no third-party relay servers and no TailRemote account.
- **Direct Mode (LAN / VPN)**: Serves the web UI, authentication, and signaling over plain HTTP (no built-in TLS) using a host-generated access token, per-IP rate limiting, and `HttpOnly`/`SameSite` session cookies, with WebRTC DTLS/SRTP for media and data. Because HTTP authentication and WebRTC signaling are unencrypted, an active or passive attacker on an untrusted LAN can intercept the access token or session cookie, or perform a man-in-the-middle attack on signaling SDP (including DTLS fingerprints). Use Direct Mode only on a trusted private LAN or inside an encrypted VPN/mesh tunnel, and never expose the Direct Mode port to the public internet or untrusted networks.
- **Computers without Tailscale**: A Windows host passes requests and media on to TailRemote hosts that announce themselves in its local network, but only for tailnet viewers with full control of it. The other computer still requires its passcode. Media stays encrypted between the viewer and that computer, but the host in between can read the signaling and the passcode, like anyone who can intercept Direct Mode.
- **Privileged input (Remote Unlock)**: On macOS, uses a minimal local-only `SMAppService` LaunchDaemon that accepts input only from the authenticated local host process for the active console user. On Windows, runs via a `LocalSystem` Windows Service that launches the host in the active console session for Session 0, lock-screen capture, and SAS (`Ctrl+Alt+Del`) access, and requires a protected admin-only installation directory (such as the standard installer).

## Explicitly Out of Scope

The following are intentional design boundaries and are not treated as security vulnerabilities:

- **Viewer permissions** apply after Tailscale or Direct Mode authentication. Full control is the default for unattended access. The host can require approval or grant view-only access. Each grant is bound to the browser page's random key, source IP and connection type. Pending requests expire after 90 seconds. A 30-second grace period allows a page to recover a dropped stream.
- **Disconnect** ends that viewer's streams and revokes its grant. It does not permanently block an identity. For ongoing restrictions, require approval, restrict Tailscale grants or rotate the Direct Mode token. Only give full control to trusted users, who can interact with the host's own desktop and controls.
- **Direct Mode transport and short codes**: Direct Mode is for trusted LAN/VPN networks only (plain HTTP signaling with a 6-character code and per-source exponential backoff).
- **Authorized viewer actions**: Once a viewer is authorized to control the remote desktop, normal desktop actions (such as file uploads, clipboard sync, or triggering an official signed host update) are expected behavior, not privilege escalation.
- **Personal file transfers**: Files transferred between your own devices intentionally omit forced Mark-of-the-Web or quarantine attributes.
- **Update checks and unsigned test builds**: Periodic update checks request `latest.json` from this fork's [latest GitHub release](https://github.com/Mailo037/tailremote/releases/latest) (no analytics or user tracking), and follow redirects only over HTTPS. Every download must match its SHA-256 checksum. A signed Windows build also requires a valid signature from the same publisher, and a macOS build signed with a Team ID requires the same Team ID. Unsigned builds skip the publisher check.
- **Unverified static/automated scans**: Reports must include a concrete, reproducible proof of concept against a running current release rather than unverified static-analysis or automated checklist output.

## Release Integrity & Privacy

- Releases on `github.com/Mailo037/tailremote/releases` are built from public source on GitHub-hosted Actions runners and ship with SHA-256 checksums (`SHA256SUMS.txt`). They have no verified publisher: the macOS app is signed ad hoc and not notarized, and the Windows files have no Authenticode signature.
- TailRemote collects zero telemetry, analytics, or user data (aside from standard HTTPS requests to GitHub for update checks and web viewer translations). All video, audio, and input stays peer-to-peer on your own network.

## Supported Versions

Security fixes are released for the latest version of TailRemote.

| Version | Supported |
| :--- | :--- |
| Latest release | Yes |
| Older releases | No (please update to the latest release) |

## Crash Dump & Diagnostic Privacy

- **Do not attach `.dmp` process/memory dumps or public cloud-drive dump links to public GitHub issues**, as memory dumps may contain private paths, clipboard contents, or session data.
- For public bug reports, share only redacted `tailremote status` output, `Copy for AI` diagnostics, or plain-text stack traces.

## Reporting a Vulnerability

**Please do not post vulnerability details in public.**

Contact [Mailo037](https://github.com/Mailo037), who maintains this fork, and ask for a private channel. If the problem also exists in the original TailRemote, use its [private vulnerability reporting](https://github.com/LewisOrton/tailremote/security/advisories/new).

Please include:
- A clear description of the vulnerability and potential impact
- Steps to reproduce or a minimal proof of concept
- Affected platform (macOS, Windows, Linux / Omarchy, or Web viewer) and TailRemote version

## Security Acknowledgments

Thanks to the following community members for responsibly reporting security improvements:

- **v2.3.0**: @ATTILA-KRB, @BenjaminJornet, @gavinmcfall, @imateusdev, @Laertees, @Liam-G, @sancri430-dev, @stilwellj1983, @sudoBrandino
