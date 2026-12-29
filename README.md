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

- **One desktop window:** the Hub has the same design and the same code on Windows, macOS and Linux.
- **Viewer access:** choose between full control, view only and ask first. You can change or disconnect a viewer at any time.
- **Android app:** save your computers, scan QR codes, see who is online and whether your phone is connected to Tailscale, answer Windows approval prompts, turn computers off and wake them, and update your computers and the app.
- **Watch your phone (beta):** share the screen of an Android phone and watch it on another device in the same Wi-Fi or through Tailscale. Click **Connect** at the phone in the list of your Windows PC, and the phone asks you to allow it. Enable Android Accessibility on the phone to send taps, swipes, text and clipboard actions back to it. Android 10 and newer can also share playback sound.
- **Network map:** see which saved computers share the same LAN as the phone or this PC, in the Android app and the desktop Hub.
- **Phone presence (beta):** let saved Windows PCs show the phone in their device list and network map, and ask for its screen with a notification while the app is closed.
- **New viewer design:** calm grey and black, with a toolbar you can move or dock to any edge.
- **Your own device names and icons:** pick a name, an icon or your own image for each computer.

The fast video, audio and network core comes from the original project.

## Download

Get the files from the [latest release](https://github.com/Mailo037/tailremote/releases/latest).

| System | Needs | File | Size |
| :--- | :--- | :--- | ---: |
| **Windows** | Windows 10 or 11 (x64) | `windows-x64-setup.exe`, or the portable `.zip` | 2.5 MB |
| **macOS** | macOS 13 or newer, Apple Silicon | `macos-arm64.dmg` | 4.1 MB |
| **Linux** | Ubuntu 24.04+ or Debian with Wayland (amd64, arm64) | `.deb` | 2.5 MB |
| **Android** (viewer, screen sharing in beta) | Android 8 or newer | `android.apk` | 0.6 MB |

Sizes are from version 2.11.0.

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
- Put your other computers to sleep, shut them down, and wake them again, from the desktop window and the Android app
- Unlock the lock screen remotely on Windows and macOS
- List, open and update your computers from the terminal, also with AI agents
- Answer Windows approval prompts (UAC) from the viewer or from a notification on your other computers and your Android phone, including the password or PIN

Some features depend on your system and graphics card.

Double-click a device to connect to it. If it is off, TailRemote wakes it first and connects as soon as it is on. To only wake it, use its menu.

Waking a computer uses Wake-on-LAN. It works best from sleep. After a shutdown, Wake-on-LAN must be on in the computer's BIOS, and many computers then only wake over a network cable. A Mac cannot be woken after a shutdown. To wake a computer from another place, one more computer with TailRemote must be on in its network.

## Shortcuts go to the other computer

On Windows, a computer you open from the TailRemote window also gets Alt+Tab, the Windows key and its shortcuts, Ctrl+Esc, Alt+F4 and Print Screen. Click into its screen first. To use them on this computer again, click another window or the taskbar. Ctrl+Alt+Del and the volume keys always stay on this computer. Both computers need this version. In a browser tab, and on macOS and Linux, this works only in full screen in Chrome or Edge.

## See how your devices are connected

Under **My Devices**, the button at the top right switches between the list and a map. The map shows this computer, your other devices, and how long each one takes to answer. Drag the devices where you want them, or drag the empty space to turn the whole map. Click a device to connect to it or to change its name and icon.

If a device has **Direct Network** on and is in the same network, the map shows a second line for **LAN**. Click a line to prefer that path for the device, or click the device and drag the path to the top. TailRemote goes back to Tailscale when the device does not answer over LAN. Tailscale stays the default because it encrypts everything. Over LAN, the page and the passcode are sent without encryption, so prefer it only in networks you trust. Turn on **Automatic** to leave the choice to TailRemote: it takes the steadier and faster path, and LAN only if it is clearly faster.

If two of your other devices are in the same network, but this computer is not, the map also shows the **LAN** and **Tailscale** lines between them, with their times. The path they use is solid. The times come from one of the two, which has to be a Windows PC with this version.

## Reach computers without Tailscale

If one of your Windows PCs has a computer in its local network that does not use Tailscale, your list and the map show it too, with the PC it is behind. Click **Connect**, and the PC in between passes everything on. You do not need another account or website.

- The computer without Tailscale needs **Direct Network** turned on. It asks for its passcode the first time.
- The PC in between has to be on, run this version, and give you **Full control**.
- Do not want to see it? Select it on the map and click **Hide**. **Show** below the devices brings it back.

Picture, sound and input stay encrypted all the way. The page and the passcode are not encrypted between the two computers in the local network, so use this only in networks you trust.

## Keep your addresses private

The TailRemote window blurs QR codes and addresses. Click one to see it, and click it again to hide it. They are also blurred again when you open another page. The button next to **Copy Link** makes a QR code bigger.

## Decide who may do what

Open **Access** in TailRemote and choose what happens when someone new connects.

- **Full control:** they can use the computer. This is the setting after installation.
- **View only:** they can watch and listen. Mouse, keyboard, clipboard, files and display settings are blocked.
- **Ask first:** you approve each new viewer. Compare the request number before you accept. Requests expire after 90 seconds.

Viewers cannot click or type in TailRemote's own windows, even with full control. Full control still covers the rest of the computer, including the terminal and task manager. Choose **View only** or **Ask first** for people you do not fully trust.

## Answer Windows prompts from another device

When Windows asks for approval, TailRemote can show the prompt on your other computers and on your Android phone. You enter the password or PIN there, without connecting first.

1. On the PC that asks, open **Notifications** and choose the devices that may answer. Turn on **Remote unlock** as well.
2. On the other computers, open **Notifications** and turn on **Notify me on this PC**. In the Android app, open **Requests** and turn on the PC.

Your computers need Tailscale for this. The Android app also works without it, in the same Wi-Fi or LAN as a Windows PC: switch TailRemote on the PC to **LAN / VPN**, scan the QR code with the app, open **Requests** in the app, and then allow the phone on the PC under **Notifications**. The QR code contains the key of the PC, so nobody else in the network can read or change your replies. Updating the PC from the phone works the same way.

Choose only your own devices: they can then approve changes to the whole PC. Allow a prompt only if you started it yourself.

## Updates

Open **Settings → About** in TailRemote to see which version runs on this computer and on your other devices, and to update them. The Android app has the same under **Settings → About TailRemote**. On Windows you can turn on **Update automatically** there. It installs updates when no one is connected. If TailRemote is installed, turn on **Remote unlock** too, because Windows asks for approval otherwise.

TailRemote looks for new versions in the releases of this fork. Version 2.6.6 and older still ask the original project, so install 2.7.0 or newer once by hand. On Arch Linux you build the package yourself, so there are no automatic updates.

## Command line

`tailremote` works in any terminal on Windows, macOS and Linux.

```sh
tailremote devices             # List your computers, who is online and which version they run
tailremote info <device>       # Show version, address and displays of a computer
tailremote connect <device>    # Open its screen
tailremote ssh <device>        # Open a terminal there (add a command to only run that)
tailremote update --check      # Look for an update (add a device to look there)
tailremote update <device>     # Install it on that device (without a name: here)
tailremote wake <device>       # Wake a sleeping computer
tailremote status              # Show how sharing works on this computer
tailremote start               # Start the host (Linux: tailremote up)
tailremote stop                # Stop the host
```

On Linux, stop the host with `systemctl --user stop tailremote-host.service`.

`<device>` is the name shown by `tailremote devices`. These commands find other computers over Tailscale.

`tailremote ssh` uses the `ssh` program of your system and your existing keys or password. The other computer must accept SSH: **OpenSSH Server** on Windows, **Remote Login** on macOS, an SSH server or `tailscale set --ssh` on Linux.

**For AI agents and scripts:** add `--json` to `devices`, `info`, `connect`, `update` or `status`. The answer has the same fields on every system. Exit code 0 means done, 1 failed, 2 wrong usage. [SKILL.md](SKILL.md) is a ready guide for agents.

## Credits and license

TailRemote was created by [Lewis Orton](https://github.com/LewisOrton). This fork is maintained by [Mailo037](https://github.com/Mailo037) and is not affiliated with the original project or Tailscale Inc. Please do not report problems with this fork to the original project.

You can find the original benchmarks, website and native apps at [tailremote.com](https://tailremote.com). They describe the original version, not this fork.

Licensed under [AGPL-3.0](LICENSE), like the original. See also [Third-party licenses](THIRD_PARTY_LICENSES.md), [Security](SECURITY.md) and [how to build it yourself](BUILD.md).
