<div align="center">

<br />

<img src="docs/assets/logo.png" width="88" height="88" alt="TailRemote" />

# TailRemote (fork)

**See and control your computer from any browser, over Tailscale or your local network.**

An unofficial fork of [TailRemote by Lewis Orton](https://github.com/LewisOrton/tailremote), with one shared desktop window, viewer access control and an Android app.

**[Download](https://github.com/Mailo037/tailremote/releases/latest)** &nbsp;·&nbsp; **[Changelog](CHANGELOG.md)** &nbsp;·&nbsp; **[Original project](https://github.com/LewisOrton/tailremote)**

<sub>
<b>English</b> · <a href="docs/i18n/README.de.md">Deutsch</a> · <a href="docs/i18n/README.fr.md">Français</a> · <a href="docs/i18n/README.es.md">Español</a> · <a href="docs/i18n/README.pt.md">Português</a> · <a href="docs/i18n/README.ja.md">日本語</a> · <a href="docs/i18n/README.ko.md">한국어</a> · <a href="docs/i18n/README.zh-CN.md">简体中文</a> · <a href="docs/i18n/README.zh-TW.md">繁體中文</a>
</sub>

</div>

<br />

Install TailRemote on the computer you want to control. Then open its link or scan its QR code on another computer, tablet or phone. Picture and sound go directly between the two devices, without a TailRemote account or a cloud server in between.

## What this fork adds

This fork started from TailRemote 2.4.0.

- **One desktop window:** the Hub has the same design and the same code on Windows, macOS and Linux. Windows releases already include it. macOS and Linux get it with the next release.
- **Viewer access:** choose between full control, view only and ask first. You can change or disconnect a viewer at any time.
- **Android app:** save your computers, scan QR codes, see who is online, and update the app from inside the app.
- **New viewer design:** calm grey and black, with a toolbar you can move or dock to any edge.
- **Your own device names and icons:** pick a name, an icon or your own image for each computer.

The fast video, audio and network core comes from the original project.

## Download

Get the files from the [latest release](https://github.com/Mailo037/tailremote/releases/latest).

| System | Needs | File | Size |
| :--- | :--- | :--- | ---: |
| **Windows** | Windows 10 or 11 (x64) | `windows-x64-setup.exe`, or the portable `.zip` | 2.3 MB |
| **macOS** | macOS 13 or newer, Apple Silicon | `macos-arm64.dmg` | 0.8 MB |
| **Linux** | Ubuntu 24.04+ or Debian with Wayland (amd64, arm64) | `.deb` | 0.3 MB |
| **Android** (viewer only) | Android 8 or newer | `android.apk` | 0.1 MB |

Sizes are from versions 2.6.5 and 2.6.6. The macOS and Linux downloads will grow once they include the Hub.

Release 2.6.6 has no macOS file. Use [2.6.5](https://github.com/Mailo037/tailremote/releases/tag/v2.6.5) on a Mac until the next release.

## Get started

1. **Install the host** on the computer you want to control.
   - **Windows:** run the setup file.
   - **macOS:** drag TailRemote to Applications, then allow **Screen Recording** and **Accessibility**.
   - **Linux:** install the `.deb` and run `systemctl --user enable --now tailremote-host.service`. See [linux/README.md](linux/README.md) for supported desktops.
2. **Pick a connection.**
   - **Tailscale:** turn on HTTPS certificates in the [Tailscale admin console](https://login.tailscale.com/admin/dns). Both devices need access to your tailnet.
   - **LAN / VPN:** switch TailRemote to this mode for your home network, Headscale, NetBird, ZeroTier or WireGuard.
3. **Connect.** Open the link shown in TailRemote or scan the QR code. Any modern browser works.

If the connection hangs with strict Tailscale rules or a firewall, allow `tcp:7443` and `udp:*` from the viewer to the host.

## What it can do

- Stream the screen with hardware HEVC or H.264, at up to 120 fps
- Play the computer's sound
- Share the clipboard and send files by drag and drop
- Touch controls for phones and tablets
- Add virtual displays, also for computers without a monitor
- Wake sleeping computers over the network
- Unlock the lock screen remotely on Windows and macOS

Some features depend on your system and graphics card.

## Decide who may do what

Open **Access** in TailRemote and choose what happens when someone new connects.

- **Full control:** they can use the computer. This is the setting after installation.
- **View only:** they can watch and listen. Mouse, keyboard, clipboard, files and display settings are blocked.
- **Ask first:** you approve each new viewer. Compare the request number before you accept. Requests expire after 90 seconds.

Viewers cannot click or type in TailRemote's own windows, even with full control. Full control still covers the rest of the computer, including the terminal and task manager. Choose **View only** or **Ask first** for people you do not fully trust.

## Updates

TailRemote looks for new versions in the releases of this fork. Version 2.6.6 and older still ask the original project, so install the next version once by hand. On Arch Linux you build the package yourself, so there are no automatic updates.

## Command line

```sh
tailremote status              # Show address, displays and devices
tailremote start               # Start the host (Linux: tailremote up)
tailremote stop                # Stop the host (Linux: systemctl --user stop tailremote-host.service)
tailremote wake <device>       # Wake a sleeping computer
```

## Build it yourself

See [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md) for the host, [hub/README.md](hub/README.md) for the desktop window, and [tailrtc/README.md](tailrtc/README.md) for the video connection.

## Credits and license

TailRemote was created by [Lewis Orton](https://github.com/LewisOrton). This fork is maintained by [Mailo037](https://github.com/Mailo037) and is not affiliated with the original project or Tailscale Inc. Please do not report problems with this fork to the original project.

You can find the original benchmarks, website and native apps at [tailremote.com](https://tailremote.com). They describe the original version, not this fork.

Licensed under [AGPL-3.0](LICENSE), like the original. See also [Third-party licenses](THIRD_PARTY_LICENSES.md) and [Security](SECURITY.md).
