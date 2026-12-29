# Changelog

All notable changes to TailRemote are documented in this file.
Each release section is the single source of truth for GitHub Release notes (extracted via `python3 scripts/extract-changelog.py <version>`).

## v2.12.0 (2026-12-29)

> A cleaner device map and the latest desktop, Android, and viewer updates.

### Highlights
- Device details now open in a separate bottom card with its own scrolling area and resize handle.
- The device map no longer shows the current PC twice when a LAN announcement has the same name.
- Includes all current desktop, Android, viewer, documentation, and UI updates.

## v2.11.4 (2026-12-27)

> Reach computers without Tailscale through another PC, and let TailRemote choose the best path.

### Highlights
- **Computers without Tailscale**: If one of your Windows PCs has a computer in its local network that does not use Tailscale, your list and the map show it too. Click **Connect**, and the PC in between passes everything on, without another account or website. The other computer needs **Direct Network** and asks for its passcode, and the PC in between needs this version and has to give you **Full control**. You can hide such computers.
- **Automatic path**: Turn on **Automatic** for a device on the map, and TailRemote uses the steadier and faster path. It takes LAN only if it is clearly faster, because Tailscale does not encrypt it.
- **Both paths between other devices**: The map shows LAN and Tailscale between two other devices as separate lines with their times, and the one they use stands out. One of the two has to be a Windows PC with this version.

### Improvements
- **Hide addresses again**: Another click on an address or QR code in the desktop window hides it. A new button next to **Copy Link** enlarges the QR code.
- **Documentation**: The guide in all languages is up to date again.

## v2.11.3 (2026-12-27)

> The Android app says whether Tailscale is connected, shortcuts go to the other computer, and a PC can ask a phone for its screen.

### Highlights
- **Tailscale in the Android app**: Devices shows whether the phone is connected to Tailscale. While it is off, your PCs say **Needs Tailscale** instead of Offline. Tap one to open Tailscale, and the app connects by itself once the PC answers.
- **Ask a phone for its screen (beta)**: Click **Connect** at a phone in the list of your Windows PC, and the phone asks you to allow it. With the app closed, a notification appears if **Show this phone** or the notifications for this PC are on. The PC and the phone need this version.
- **Shortcuts go to the other computer**: On Windows, a computer you open from the TailRemote window also gets Alt+Tab, the Windows key, Alt+F4, and Print Screen. Both computers need this version.
- **Double-click to connect**: Double-click a device in the desktop window. If it is off, TailRemote wakes it first and then connects.
- **Hidden addresses**: The desktop window blurs addresses and QR codes until you click them.
- **Choose the path by dragging**: Drag LAN or Tailscale to the top of a device to prefer it. The map also shows when two of your other devices share a network.

### Improvements
- **Desktop window**: The sidebar can be folded with a button or Ctrl+B, and tooltips match the rest of the window.
- **Android device list**: The list comes before the network map. Swiping left shows **Info** and **Connect** or **Wake up**. **Open when the app starts** in the menu of a PC now turns this on right away.

### Fixes
- **Actions in the Android app**: A swiped row no longer closes, and taps no longer get lost, when a PC answers at that moment.
- **Wrong Tailscale state on the phone**: Another VPN or some mobile networks no longer count as Tailscale.
- **Removed start device**: Removing the PC that opens at the start no longer makes another PC open instead.

## v2.11.2 (2026-12-27)

> A tidy network map in the desktop window.

### Highlights
- **Fold the network map**: Click **Network** in the desktop window to fold the map. It stays that way after a restart.

### Fixes
- **Network map in the desktop window**: The boxes no longer cover each other. They shrink when the window is narrow, and the connection and its delay are inside the box.
- **Colours in the Android app**: Only devices in the same network are blue in the device list. **Other network** is grey now.

## v2.11.1 (2026-12-27)

> A phone that shares its screen appears on your PCs by itself, and the Android app is easier to read.

### Highlights
- **Shared phones appear in the device list (beta)**: While an Android phone shares its screen, your saved Windows PCs list it with a **Connect** button, so there is no address or code to type. Other phones that saved the same PC with its QR code see it too. The PC and the phone need this version. The address and the code are still there for other devices.
- **Show this phone (beta)**: A switch in the Android app lets your saved Windows PCs show the phone in their device list, also without sharing the screen.
- **Network map**: The Android app and the desktop window show which devices are in the same network. In the Android app you can fold the map.
- **Quick answers to approval prompts**: Prompts in the Android app are folded, and you can allow or deny them without opening them. A prompt that needs a password opens and waits for it.
- **Updates in the device list**: PCs with a newer version have a small badge on their icon in the Android app. The update is in the menu of the PC, and the separate Updates page is gone. The desktop window shows versions and updates in the list too.
- **Swipe actions**: Swipe a device in the Android app to edit, remove, connect, or wake it.

### Fixes
- **Android layout**: The title stays at the top while you scroll, the content is no longer cut off by a bar at the bottom, and long device names have more room.
- **Token dialog in the viewer**: The dialog for the access token is more compact and shows errors next to the field.
- **Flags in the language menus**: The Android app and the desktop window show a flag for each language.

## v2.11.0 (2026-12-26)

> Watch your Android phone from another device (beta), see your devices on a map, and a redesigned viewer and Android app.

### Highlights
- **Watch your Android phone (beta)**: Under **Settings → Share this screen**, the Android app shows an address and a code. Open the address in the browser of another device in the same Wi-Fi or through Tailscale, enter the code, and watch the phone. Android asks on the phone every time before it starts. View only and without sound for now, one viewer at a time.
- **See your devices on a map**: **My Devices** in the desktop window can switch from the list to a map that shows how your devices are connected and how long each one takes to answer. Click a line to prefer the local network over Tailscale for a device that has **Direct Network** on.
- **Info page for every PC**: The menu of a PC in the Android app has a new **Info** page with system, processor, memory, storage, battery, and Tailscale version. It can also keep the PC awake and update Tailscale. The PC needs this version for it.
- **Disconnect button and new menus in the viewer**: A red **Disconnect** button ends the session and returns to the device list in the Android app. The loading screen is more compact and can always be closed, and the menus for display, stream, and permissions have icons and real switches.
- **Easier Android app**: Swipe between the screens, pull down to refresh, and choose the language under Settings. Status is plain coloured text, and the main buttons have icons.
- **Windows show the device name and icon**: A window opened from the desktop window has the name and icon you gave the device, in the title and in the taskbar.
- **New Android icon**: The icon fills the whole shape instead of sitting on a white background, and supports themed icons.

### Fixes
- **Sheets in the Android app**: They now end at the edge of the screen, with their buttons above the navigation bar.
- **Loading screen on phones**: It is centred again.
- **Permissions while only watching**: The viewer hides the **Permissions** button when it may only watch, because the switches have no effect there.

## v2.10.0 (2026-12-26)

> Safer power actions, a clearer layout, and versions in About.

### Highlights
- **Wake check before power actions**: The Hub and Android app check for a nearby device that can wake the PC before Sleep or Shut down. If none is found, the user can cancel or confirm the action.
- **Clearer Android landscape layout**: The app uses a desktop-like sidebar when there is room, with About under Settings.
- **Versions in About**: The Android app and Hub show their own version in Settings → About. PC updates stay in their own Updates page.
- **Clearer menus**: Device menus now use divider lines between normal, power, and remove actions.

## v2.9.0 (2026-12-26)

> Per-host connection permissions in the web viewer, faster Windows Remote Unlock setup and boot recovery, and sharper video streaming.

### Highlights
- **Connection permissions in the web viewer**: A new **Permissions** card in the viewer toolbar lets you turn **Remote control**, **Clipboard**, and **File transfers** off or on for the current host. All three start enabled, your choices are remembered per host in that browser, and the button highlights when anything is turned off.
- **Turn on Remote Unlock from Windows onboarding**: When TailRemote is installed on Windows, the onboarding checklist in the Hub now offers a direct **Turn on** button for Remote Unlock instead of only marking it optional.
- **Reliable Windows service recovery at boot**: Installing the Remote Unlock service now configures automatic restart on failure and keeps it out of delayed auto-start so it is ready at the Windows sign-in screen after every boot.

### Fixes
- **Sharper H.264 streams and 1:1 desktop view**: The host now prefers a higher supported H.264 decoding level instead of falling back to a lower-level profile that forces downscaling. Switching monitors, raising FPS, leaving Data Saver, or using 1:1 view on desktop now renegotiates the stream when more decoding headroom is needed, keeping full pixels in 1:1 view even on a smaller screen.
- **NVENC bitrate adaptation and frame pacing on Windows**: NVIDIA encoders now use CBR with live buffer updates and a lower minimum QP so bitrate adapts smoothly to network changes in both H.264 and HEVC, and static-frame bursts are capped so moving frames right after idle periods are not starved.
- **Complete release checksums**: `SHA256SUMS.txt` now includes every uploaded release file including `latest.json`, and updates its hash when macOS files are attached.

## v2.8.0 (2026-12-25)

> Put your other computers to sleep, shut them down, and wake them again, from the desktop window and the Android app.

### Highlights
- **Turn computers off from anywhere**: The menu of every device that is online now has **Sleep** and **Shut down**, in the desktop window and in the Android app. Shut down asks once more before it happens. If someone else is signed in on a Windows PC, TailRemote tells you first, and only another Shut down goes ahead anyway.
- **Wake them again from your phone**: A PC that is off shows **Wake up** in the Android app. In the same Wi-Fi the phone wakes it directly. From elsewhere, another computer with TailRemote that is on in the same network does it for you.
- **See what happens**: The device says that it is going to sleep, shutting down, or waking up until it really is off or back online, and tells you when it takes too long.

This needs version 2.8.0 on the computer you want to turn off, and full control there. With a PC saved from its LAN / VPN QR code, the PC also has to allow the phone under **Notifications**.

Waking works best from sleep. After a shutdown, Wake-on-LAN must be on in the computer's BIOS, and many computers then only wake over a network cable. A Mac cannot be woken after a shutdown. The first shutdown of a Mac may need your approval on the Mac.

### Fixes
- **Waking a computer through another one**: Since 2.6.0, the other computer refused every request to send the wake signal. It works again when that computer gives yours full control.
- **Waking a Windows PC with cable and Wi-Fi**: The wake signal now goes to every network card of the PC in your network, not only to the first one.

## v2.7.3 (2026-12-25)

> Answer Windows approval prompts and update your PCs from your phone. Fixes installing on Windows accounts without administrator rights, and installing again right after an uninstall.

### Highlights
- **Answer Windows approval prompts on your phone**: The Android app has a new **Requests** tab. When Windows asks for approval (UAC) on one of your PCs, you see a picture of the prompt there and allow or deny it, with the password or PIN if Windows wants one. You do not have to connect. The code is never saved.
- **Notifications on your phone**: Turn on a PC under Requests, and the phone notifies you even when the app is closed. This is off by default. The PC also has to allow the phone: open **Notifications** in TailRemote on the PC, where Android phones now show up in the list.
- **Works without Tailscale in your own Wi-Fi**: Switch TailRemote on a Windows PC to **LAN / VPN** and scan its QR code with the app. Prompts, notifications, and updates then work in the same network. The QR code now contains the key of the PC, so your replies and the password or PIN are encrypted on the way. Scan the QR code again for PCs you saved before.
- **Updates tab in the Android app**: See which version the app and each PC run, and update them one by one or all at once.

### Fixes
- **Updating a PC from the Android app**: The PC refused every update request from the phone, because the app did not send all it needs. It works now.
- **Clearer Android app**: Icons no longer sit on filled tiles, and rows are more compact.
- **Silent setup on Windows with a separate administrator account**: After `/VERYSILENT`, TailRemote started under the account that approved the prompt. The signed-in user could then no longer reach the host, and the Hub kept waiting for it. It now starts for the signed-in user.
- **Install again right after an uninstall on Windows**: The uninstaller left `TailRemote.exe` behind and marked it for deletion at the next restart. Setup then refused the folder because it was not empty, and Windows could later delete a new installation. The uninstaller now removes everything, and setup clears what older versions left behind.

## v2.7.0 (2026-12-25)

> Answer Windows approval prompts from anywhere, one Hub window on every system, updates from this fork, and new terminal commands.

**Install this version once by hand.** Version 2.6.6 and older on Windows, macOS, and Linux still look for updates in the original project. From 2.7.0 on, updates come from this fork.

### Highlights
- **Viewers can no longer operate TailRemote itself**: Clicks and typing from a remote viewer are ignored in the TailRemote window, tray menu, and installer, so nobody can raise their own access, remove others, or quit the host from a session. Someone at the computer can use them as before.
- **Answer Windows approval prompts remotely**: When Windows asks for approval (UAC), the viewer shows a card with Allow and Deny. If Windows wants a password or PIN, enter it there and TailRemote types it into the prompt. The code is never saved. This needs Remote Unlock on the PC and full control.
- **Get notified on your other computers**: Choose under Notifications which devices may answer for a PC. When Windows asks there, a small window opens on those devices with a picture of the prompt and a field for the password or PIN. You do not have to connect. Windows, macOS, and Linux can receive these prompts over Tailscale; both sides are off by default.
- **More commands in the terminal**: `tailremote devices`, `info`, `connect`, `ssh`, and `update` work the same on Windows, macOS, and Linux, also for your other computers. `update --check` only looks for an update. With `--json`, AI agents and scripts can read the output.

### Updates
- **Updates come from this fork**: All hosts now look for updates in the releases of `Mailo037/tailremote` instead of the original project. The apps no longer download translations from the original project either. Help links point to this fork.
- **Stricter update checks**: Update checks follow redirects only over HTTPS. Linux no longer offers an update without a SHA-256 checksum or without a package for the system, and signed Windows builds only accept updates from their own publisher.
- **Automatic updates on Windows**: A new switch under Info installs updates by itself once nobody has been connected for two minutes. It is off by default. An installed TailRemote needs Remote Unlock for this, because Windows asks for approval otherwise.

### Hub
- **Sidebar and clearer layout**: Share, Devices, Access, Notifications, Settings, and Info are pages in a sidebar. Settings that belong together share one background, and the filled tiles behind icons are gone.
- **Info page**: Shows the version of TailRemote on this computer and on your other devices, and updates them from there.
- **The same window on Linux**: The Linux packages now include the Hub, and `tailremote` opens it. If the Hub is missing or cannot start, `tailremote` says why and exits with an error. The previous built-in window and its `panel` options `--native`, `--theme`, `--render-preview`, and `--scale` are gone. The host itself still runs without a desktop. The packages now need WebKitGTK 4.1 and GTK 3.
- **The same window on macOS**: TailRemote.app now contains the Hub and opens it from the menu bar, the Dock, and Finder. The previous built-in window is gone; if the Hub is missing or does not start, TailRemote shows an error and keeps sharing. Viewer access, Launch at Login, Remote Unlock, and permissions work from the Hub, and remote viewers cannot click or type in it.
- **Wake devices without a running host on Linux**: The Hub lists and wakes devices even while sharing is off. `tailremote peers` and `tailremote wake <device>` do the same in a terminal.
- **LAN / VPN addresses on Linux**: The Hub shows links and QR codes for every local address.
- **All nine languages**: The Hub now offers the same languages as the web viewer and follows the system language by default.
- **macOS permissions**: Missing Screen Recording and Accessibility permissions are shown with an Allow button.

## v2.6.6 (2026-12-24)

> Fixes Remote Unlock setup on some Windows PCs and the Android app version.

### Fixes
- **Remote Unlock setup on Windows**: Setup no longer fails with "Remote Unlock could not be set up" on PCs where signed-in users have Modify rights on the system drive root. All other install folder checks stay as strict as before.
- **Android app version**: The app now reports its real version instead of always showing 1.0.0, so it no longer offers an update that is already installed. The build fails if the APK version is wrong.
- **Android updates install in place**: Releases are now signed with one permanent key. Earlier releases each used a different key, so uninstall the old Android app once before installing v2.6.6. Later updates install normally.

## v2.6.5 (2026-12-23)

> Android QR code scanner and native in-app APK self-updater.

### Highlights
- **Android in-app QR code scanner**: Scan TailRemote Tailscale, LAN/Direct, or `tailremote://` QR codes directly inside the Android app from the top bar, empty state, or Add Host sheet, with runtime camera permissions, flashlight toggle, and photo/screenshot fallback.
- **Android in-app self-update**: Check the installed Android app version against the latest GitHub release, download the updated APK inside the app with a live progress bar, and launch Android's native package installer directly via `ApkFileProvider` without opening a browser.
- **Unified brand icon**: Updated the Android launcher top bar icon to match the neutral Variant C desktop Hub and installer tile.

## v2.6.4 (2026-12-23)

> Redesigned Windows installer and uninstaller windows to match the Tauri Hub UI.

### Highlights
- **Hub-matched Windows Install & Uninstall UI**: Replaced the legacy blue installer icon and checkboxes in `windows/installer/Installer.cpp` with the flat Variant C titlebar, neutral monitor tile, version badge, Hub-style toggle switches, dedicated rounded `Change...` button, full untruncated `Privacy & Terms` link, compact Uninstall view with `Cancel` and destructive red `Uninstall` action, animated progress bar, and zero focus outlines.

## v2.6.3 (2026-12-23)

> Single integrated Windows installer bundling the Tauri Hub UI (`TailRemoteHub.exe`) alongside the native host and Web assets.

### Highlights
- **Integrated Windows app installer**: `TailRemote-2.6.3-windows-x64-setup.exe` and `.zip` now bundle `TailRemoteHub.exe` directly into the installed app folder (`Program Files\TailRemote`). Opening TailRemote from the Start Menu, Desktop shortcut, or System Tray launches the new Tauri Hub UI instead of the legacy Win32 panel.
- **Single-instance Hub and clean tray ownership**: Opening TailRemote while the Hub window is already open focuses the existing window; when installed alongside `TailRemote.exe`, the host owns the tray icon so no duplicate tray icons appear, and the Hub auto-starts the sibling host if needed.

### Fixes
- **Clean upgrades and uninstalls**: Updated `InstallerCore.cpp` and `UpdaterApply.cpp` to cleanly stop, replace, and remove `TailRemoteHub.exe` during upgrades, OTA updates, and uninstallation.

## v2.6.2 (2026-12-23)

> Bugfix release for Windows Remote Unlock elevation, host CLI argument parsing, and missing Web asset detection.

### Fixes
- **No duplicate host window on Remote Unlock**: Replaced PowerShell `Start-Process` elevation in the Tauri Hub with direct Win32 `ShellExecuteExW` calls so `--install-service` and `--uninstall-service` are passed without trailing whitespace and never open the legacy Win32 panel window.
- **Robust Windows host flag parsing**: Parsed `--service`, `--install-service`, `--uninstall-service`, `--start-service`, `--request-start-service`, `--host`, and `--tray` via `CommandLineToArgvW` in `windows/host/Main.cpp`.
- **Clean missing Web assets handling**: The Tauri Hub now verifies `Web/index.html` alongside `TailRemote.exe` before starting the host or installing the service, showing a clear repair prompt with a direct Setup download button instead of a native error dialog.

## v2.6.1 (2026-12-23)

> Bugfix release for the desktop Tauri Hub UI.

### Fixes
- **Removed extra bottom padding on Share card**: Hid the empty action container when no share actions are visible, and added a one-click **Start Host** button when the local host binary is installed but stopped.
- **Offline Settings and Update checks**: Enabled **Launch at login** (direct OS startup management), **Remote unlock** (interactive Windows service toggle), and **Check for Updates** (direct GitHub Releases fallback) in the Tauri Hub even while the local TailRemote host is offline.

## v2.6.0 (2026-12-23)

> Second minor release of this fork, adding viewer access management across hosts, a cross-platform Tauri Hub desktop UI with onboarding and dedicated settings, and Android Tailscale status plus remote host updates.

### Highlights
- **Viewer access management**: Choose a default for new connections (Full control, View only, or Ask first), approve or deny pending viewers, switch permissions live, and disconnect or block/unblock devices across Windows, macOS, and Linux hosts.
- **Unified Tauri desktop Hub UI**: Cross-platform desktop UI (`hub/`) sharing one HTML/CSS/JS codebase across Windows, macOS, and Linux, featuring Tailscale and LAN/VPN sharing with QR codes, device management with custom names and icons, a full Viewer Access page, a 3-step onboarding walkthrough, and a dedicated Settings page (language, launch at login, remote unlock status, updates, and setup guide).
- **Android Tailscale status and remote host updates**: See whether Tailscale is connected, off, or not installed directly on the Android launcher (with one-tap open/install), view each PC's live TailRemote version, check for updates, and trigger 1-tap remote host updates with progress tracking straight from your phone.
- **Updated Windows installer UI**: Aligned `windows/installer/Installer.cpp` with the flat dark Variant C design tokens, removing gradients, outlines, and divider lines.

### Fixes
- **Clean focus styling**: Removed distracting browser and native focus outlines across the Tauri Hub, web viewer, Android launcher, and Windows panel.
- **Remote update checks**: Allowed authenticated Tailnet viewers with full control permission to call `POST /api/update/check` alongside `POST /api/update/install` on Windows and macOS hosts.

## v2.5.0 (2026-12-23)

> First minor release of this fork, based on TailRemote v2.4.0. The new host window is available on Windows; the Linux and macOS windows follow in a later release.

### Highlights
- **New viewer design**: Calm grey and black surfaces, matching icons, custom dropdowns and context menus, and a toolbar that can be dragged anywhere or docked to an edge or corner.
- **Android app**: Lightweight viewer with a saved host list, online status, custom names, icons or images, and optional auto-connect.
- **New Windows host window**: Same design as the viewer, with even spacing, no outlines, and neutral buttons. Highlighted buttons mean an action is needed.
- **Rename devices on Windows**: Give every device its own name, one of 11 icons, or your own image from the three-dot or right-click menu.
- **Tailscale control on Windows**: See whether Tailscale is on, off, signed out, or missing, and fix it with one button. The status now says "LAN only" or "Offline" instead of "Ready" when Tailscale is not running.
- **Automatic builds**: Windows, macOS, Linux, and Android packages are built for every release.

### Fixes
- **Input**: Fixed duplicated digits and a missing Enter with Samsung keyboards, and Ctrl+wheel steps in Windows apps.
- **Windows**: Fixed audio dropouts from a loopback buffer that was too small, and driver crashes when virtual displays change.
- **Linux**: Read PipeWire MemFd frames that arrive without a mapping, and stop drawing new panel frames while the display is off.
- **Network**: Offer both IPv4 and IPv6 Tailscale addresses, which helps with shared devices.

## v2.4.0 (2026-12-21)

> Native apps for iPad, Android, Desktop & Steam Deck: [tailremote.com/apps](https://tailremote.com/apps/) (feedback: [#179](https://github.com/LewisOrton/tailremote/issues/179)).

### Highlights
- **Ubuntu & Debian Linux support (`.deb`, amd64 / arm64) and broader Wayland desktop support**: Added `.deb` packages with in-app update support, `xdg-desktop-portal` + PipeWire capture and RemoteDesktop/EIS input for GNOME and KDE Plasma 6, Sway headless virtual displays, native portal virtual displays with dynamic resolution resizing, and runtime software H.264 fallback.
- **Map-like mobile touch gestures**: Added momentum pan and scroll inertia, rubber-band edge bounce, one-handed tap-and-drag thumb zoom with deferred single-tap clicks, velocity-based touch mouse-mode pointer acceleration, crisper click feedback, and faster PWA shell startup.
- **On-demand 120 Hz macOS virtual displays**: Enabled native 120 Hz virtual display mode on macOS hosts with capped HEVC PTS stepping.
- **Direct Network default when Tailscale is absent & persistent auth**: Automatically enables Direct Network on macOS, Windows, and Linux when Tailscale is not installed, persists Direct Network session cookies across restarts, and advertises `_tailremote._tcp` over mDNS for native apps.
- **Binary WebRTC DataChannel protocol**: Migrated all uplink and downlink DataChannel control and input frames across macOS, Windows, Linux, and Web to compact binary opcodes with zero JSON parsing on the DataChannel.
- **Leaner OTA & Linux packages**: Switched macOS OTA archives to ARM64 BCJ `.tar.xz` (macOS 14+) and enabled `-Oz` / `DT_RELR` / extreme xz compression for Linux packages.
- **Signed installer sizes**: macOS `595 KB` `.dmg` (`499 KB` ARM64 `.tar.xz` OTA), Windows `558 KB` EV-signed `setup.exe` (`695 KB` `.zip`), Linux `312 KB` amd64 `.deb` / `300 KB` arm64 `.deb` / `324 KB` Arch `.pkg.tar.zst`.

### Fixes
- **Windows Remote Unlock & panel reliability**: Guarded Windows Graphics Capture initialization with an SEH fallback to DXGI Desktop Duplication to prevent `0xc0000409` crashes under the SYSTEM service on Windows 10 (#233, #236), added Direct2D software render target fallback for blank white panels (#171), added cooldown expiry to tray bridge PID suppression (#216), and hardened updater drain, installer COM launch, and software NV12 buffer reuse.
- **Linux GPU, VA-API & panel fixes**: Aligned linear DMA-BUF strides for Intel `iHD` VA-VPP to eliminate diagonal skew on non-64-byte-aligned virtual display resolutions, honored required VA-API HEVC AMP flags on Intel Iris Xe (#187), selected the compositor's DRM render node on multi-GPU hosts (#221), fixed idle panel CPU spin (#230), enabled Linux text input injection for mobile keyboards (#185), added fractional scale rendering and CSD to the Wayland panel, and fixed portal reconnects and DMA-BUF-to-SHM PipeWire renegotiation.
- **macOS daemon, input & status fixes**: Auto-refreshed the privileged input daemon after app updates (#234), added ASCII hardware key mapping so mobile keyboards work on the macOS lock screen (#184), cached Screen Recording and Login Items status off the HTTP request path (#205), preferred renamed Tailscale machine names in My Devices (#173), and stabilized CoreGraphics display enumeration.
- **iOS, iPadOS & Web viewer fixes**: Enabled automatic H.265 selection with explicit `fmtp` level-id on iOS/iPadOS WebKit (#192, #198), added a two-stage stalled video presentation watchdog for iPad Safari PWAs (#193), preserved 1:1 scroll position on display panel refresh (#201), restored touch cursor scale after tapping (#202), and failed folder drops cleanly on read error instead of reporting partial uploads as success (#200).
- **Transport, audio & LAN pacing**: Unified the desktop Opus audio packet ceiling at 1200 bytes to eliminate stereo peak dropouts, expanded the TailRTC TX slab to 2048 slots, raised LAN path impairment thresholds and pacer burst headroom, paced hover settle retransmits past 60 Hz, and hardened SDP, SCTP, and session teardown paths.

## v2.3.2 (2026-12-19)

> Windows hotfix release (macOS remains on v2.3.1, Linux remains on v2.3.0). Native apps for iOS, Android & Steam: [tailremote.com/apps](https://tailremote.com/apps/).

### Fixes
- **Windows remote cursor visibility (#199)**: Kept the remote cursor visible when Windows reports touch-suppressed cursor state, runs without a physical mouse attached, or runs in Remote Unlock SYSTEM service mode.

## v2.3.1 (2026-12-19)

> macOS hotfix release (Windows and Linux remain on v2.3.0). Native apps for iOS, Android & Steam: [tailremote.com/apps](https://tailremote.com/apps/).

### Fixes
- **macOS Tailscale Serve 403 regression (#188)**: Accepted Mac App Store Tailscale code signatures alongside Developer ID builds in loopback proxy verification, and handled restricted kernel socket table lookups on macOS 27 so both Mac App Store and standalone Tailscale Serve connections work reliably.

## v2.3.0 (2026-12-19)

> Native apps for iOS, Android & Steam: [tailremote.com/apps](https://tailremote.com/apps/) (feedback: [#179](https://github.com/LewisOrton/tailremote/issues/179)).

### Highlights
- **Color-accurate wide-gamut & HDR10 streaming (ITU-T H.273 / CICP)**: Added native Display P3 wide-gamut streaming on macOS, opt-in 10-bit HDR10 (BT.2020 / PQ) streaming on Windows (#12), and accurate sRGB BT.709 VUI colorimetry signaling on Linux NVENC and VA-API encoders.
- **Cross-OS Swap Ctrl / Cmd & fullscreen system key lock**: Added an optional Swap Ctrl / Cmd toggle in Advanced & diagnostics for macOS <-> Windows/Linux workflows (#15), plus full system shortcut locking in fullscreen mode with automatic key release on exit.
- **Per-device multi-window coexistence & automatic takeover**: Multiple viewer windows on the same device now coexist cleanly, while connecting from a different device smoothly takes over the active session (#81).
- **In-app release notes & 8-language native copy polish**: macOS and Windows update prompts now show concise release notes before installing, alongside a full localization polish across all 8 non-English languages and updated READMEs.
- **Opus stereo audio & cross-platform trackpad magnify**: Negotiated stereo Opus audio end-to-end, followed Windows default playback device changes automatically, and added pinch-to-zoom magnify gesture handling on Windows and Linux hosts.
- **Signed installer sizes**: macOS `.dmg` `567 KB` (`550 KB` `.tar.xz` OTA), Windows `setup.exe` `542 KB`, Arch Linux `.pkg.tar.zst` `272 KB`.

### Fixes
- **Windows encoding, capture & Remote Unlock reliability**: Switched Windows MFT encoding to async callbacks with bounded teardown (#157), fixed 120 Hz WGC capture cadence and encoder shutdown crashes (#46, #60), added AMD AMF zero-frame hardware fallback and BT.709 SDR transfer, ran clipboard file reads and downloads in the active session user context under Remote Unlock (#65), and improved locked-session and virtual display driver diagnostics (#147, #148).
- **macOS Tailscale, appearance & app polish**: Preserved active Tailscale Serve routes across transient reconnects (#145), added a main menu so Command+Q quits from the Hub window (#168), aligned the macOS app icon padding to standard squircle bounds (#165), fixed light-mode status badge contrast (#143), restored virtual display modes cleanly after all viewers disconnect, and surfaced non-modal feedback for Launch at Login and Remote Unlock failures.
- **Linux VA-API & Tailscale reliability**: Selected 32x32 default HEVC CTU geometry for Intel Gen9 `EncSlice` VA-API (#117), isolated `tailscale status --json` stderr and logged `tailscale serve` errors (#163, #164), and preserved startup headless display ownership across mode changes.
- **Web & mobile viewer fixes**: Added manual Display Match/Restore controls on phone viewers (#128, #129), auto-resumed unexpectedly paused video on iPadOS/iOS (#149), probed H.264 Main levels in viewer offers (#139), fixed dual-stack ICE/DTLS handshakes for Firefox (#146), resolved `169.254.x.x` link-local Direct Network ICE candidates, and fixed Ctrl+Wheel routing, fractional wheel deltas, and disconnect input release.
- **Security hardening across hosts and transport**: Enforced per-boot loopback management capability keys, verified loopback Tailscale proxy peers on macOS and Linux, enforced macOS session route ownership and console-user validation in the privileged input daemon, hardened Windows service install paths, named pipes, WinHTTP redirects, and uninstaller env passing, stripped bidi control characters from uploaded filenames, and hardened TailRTC SDP, DTLS, SRTCP, and SCTP parsing.

## v2.2.0 (2026-12-17)

### Highlights
- **Phone-matched macOS virtual displays**: Create a dedicated macOS virtual display matched to your iPhone or Android screen aspect ratio straight from your phone browser, giving you a macOS desktop monitor fit to your phone.
- **1-click inline display switcher and iPad/mobile Match Screen polish**: Added a flat inline display switcher in the viewer toolbar for 2 to 4 displays (#28), streamlined the Display popover with aligned action controls, and added orientation-aware and standalone PWA stage matching for iPad and mobile viewers (#91, #92).
- **Default Chromium browser support**: Launch the frameless viewer in your default Chromium-based browser (such as Brave, Edge, Vivaldi, Arc, or Helium) across macOS, Windows, and Linux instead of forcing Chrome (#32).
- **Linux update notifications and 1-click terminal upgrade**: Added automatic update checks, a footer update pill, and a 1-click terminal upgrade launcher to the Linux Wayland panel.
- **Weak-network pacing, on-demand viewer locales, and leaner builds**: Improved low-RTT weak-network congestion pacing and playout delay, switched non-English viewer language packs to load on demand with local caching, simplified user-facing error copy across web, macOS, Windows, and Linux, rendered the app icon in the Windows installer header, and trimmed binary overhead across platforms.
- **Signed installer sizes**: macOS `.dmg` `541 KB` (`524 KB` `.tar.xz` OTA), Windows `setup.exe` `512 KB`, Arch Linux `.pkg.tar.zst` `262 KB`.

### Fixes
- **macOS auto-hide Dock reveal**: Preserve exact screen-edge pointer coordinates and deltas so the macOS auto-hide Dock reveals reliably from remote browsers (#39).
- **macOS display wake after unlock**: Keep the macOS user-activity power assertion alive across display wake and active remote sessions so unlocked displays do not immediately turn off again (#107).
- **macOS Tailscale detection and readiness**: Detect the Tailscale binary inside localized macOS application bundles (#82) and report a clear readiness error when Tailscale is running in userspace networking mode (#84).
- **iPad hardware keyboard shortcuts**: Release modifier-chord keys omitted by Apple browsers and restore stage focus so hardware keyboard shortcuts keep working (#88).
- **International keyboards and IME keys**: Sync the Wayland virtual keyboard keymap and active layout group with the Linux host (#73), map Korean Han/Eng (`Lang1` / `HangulMode`) to `VK_HANGUL` on Windows (#93), and map remaining IME, media, context menu, and `IntlHash` key codes across hosts.
- **Web viewer clipboard and foreground watchdog**: Restore the missing decoded-frame helper in the foreground watchdog (#65) and add HTTP and Safari clipboard sync fallbacks in the web viewer.
- **Windows virtual display and Remote Unlock diagnostics**: Detect when the virtual display driver is disabled in status and display creation (#67), report structured Remote Unlock setup failures including unconfigured stopped services (#69), and refresh secure desktop state cleanly after blocking capture reads.
- **Direct Network custom port visibility**: Keep the Direct Network port editor visible while Direct Network is disabled on macOS and Windows so you can configure a custom port before enabling it (#105).
- **Release, packaging, and security hardening**: Remove Arch package UFW hook mutations and pin `esbuild` across release builds (#56), document plain HTTP transport for LAN and VPN Direct Network mode in `SECURITY.md` (#61), and enforce fail-closed macOS Developer ID signing and notarization in release workflows (#62).

## v2.1.0 (2026-12-15)

### Highlights
- **Faster trans-Pacific WAN and Wi-Fi frame pacing**: Aligned Windows and macOS capture cadence with RTT-adaptive playout delay, PeakConstrainedVBR, and congestion pacing for smoother 60 fps browser streaming with zero freezes.
- **Windows Ctrl+Alt+Del (SAS) support**: Added a Ctrl+Alt+Del button in the viewer toolbar backed by the Windows Remote Unlock service (#24, #51).
- **Native file drag-and-drop and Linux Direct Network persistence**: Improved macOS/Windows drop-target handling and native drag injection, plus Linux Direct Network persistence, Wake-on-LAN relay, and XDG Omarchy theme support.
- **Linux system OpenSSL 3 and leaner binaries**: Switched Linux `tailrtc` builds to system OpenSSL 3 with leaner macOS, Windows, and Arch Linux packages.
- **Signed installer sizes**: macOS `.dmg` `540 KB` (`522 KB` `.tar.xz` OTA), Windows `setup.exe` `512 KB`, Arch Linux `.pkg.tar.zst` `258 KB`.

### Fixes
- **macOS self-updater bundle validation**: Resolve symlinks via `realpath` and verify bundle ID and app structure before replacing the installed app (#27), and fix menu bar update click handling (#19).
- **Linux Xwayland startup crash**: Added XKB lock indicator definitions to the Linux virtual keyboard keymap so `fcitx5` and Xwayland no longer crash on host startup (#30).
- **Windows lock screen and display switching**: Respawn the Windows capture thread on secure desktop switches (#33), preserve virtual display refresh rate across mode changes, and keep WebRTC sessions connected during display mode switches (#42).
- **Direct Network adapter ranking**: Prioritize physical LAN interfaces over virtual/host-only adapters on Windows and exclude `198.18.0.0/15` on macOS (#38).
- **Notch-aware Match Screen and display mode sync**: Use usable fullscreen viewport dimensions on notched MacBooks (#40) and prevent stale status refreshes from overwriting applied display modes.
- **Input and wake reliability**: Forward mouse Back/Forward side buttons instead of triggering browser navigation (#25), preserve physical key forwarding with active CJK IMEs (#26), and recover macOS capture cleanly after sleep/wake.
- **Release pipeline hardening**: Pin build tool and action versions and restrict release asset overwrites to drafts (#56).

## v2.0.0 (2026-12-12)

### Highlights
- **Native Linux / Omarchy (Arch Linux & Hyprland) host**: Pure-C11 host packaged as a `~293 KB` Arch `.pkg.tar.zst` with a native Wayland control panel, hardware VA-API (AMD & Intel) and NVENC H.264/HEVC encoding, PipeWire Opus stereo audio, virtual displays, Wayland drag-and-drop and clipboard sync, automatic DPMS display wake and sleep inhibit, Wake-on-LAN (`/api/wake`), and automatic `ufw` `tailscale0` rule setup on package install.
- **Cross-platform file drag-and-drop & clipboard polish**: Seamless file drag-and-drop, file-manager drop targeting, and clipboard sync across macOS, Windows, and Linux.
- **Streaming, TailHTTP & visual polish**: Streaming and latency improvements, TailHTTP static file and bundled web asset optimizations, automatic system and browser language detection across all 9 locales, updated 3D app icons, and mobile touch viewer refinements (one-handed mouse dock hold-and-slide drag, responsive dock scaling, grouped arrow keys, **Maxxing** and **Data Saver** stream modes, and compact WebRTC stats in **Copy for AI** diagnostics).
- **Reliability & updates**: Windows GPU-less VM software capture and H.264 fallback, more reliable automatic Windows Firewall setup across all network profiles, independent per-platform update version tracking, and improved Hub window stability across platforms.

## v1.2.2 (2026-12-10)

### Fixes
- **macOS launch crash fix**: Fixed an Objective-C runtime crash (`SIGABRT`) that could occur when opening or resizing the TailRemote Hub window in `v1.2.1`. Windows binaries are unchanged from the signed `v1.2.1` release.

## v1.2.1 (2026-12-10)

### Highlights
- **Both installers back under 500 KB**: Trimmed binary and packaging overhead across both platforms and added a strict `< 500 KB` CI size gate on every release.
- **Windows hardware encoder sharpness & bitrate control**: Improved NVIDIA NVENC, Intel Quick Sync, and AMD AMF rate control and post-scroll text refinement across 1080p, 1440p, and 4K.
- **High-RTT weak-network recovery**: Improved TailRTC congestion recovery, NACK/RTX pacing, and static-frame refinement on 150-240 ms links.

### Fixes
- **macOS Spaces & Mission Control shortcuts (#14)**: Preserved native CoreGraphics arrow and function key classification flags so `Ctrl+Arrow` switches Spaces and triggers Mission Control reliably from remote browsers.
- **Windows hybrid-GPU Remote Unlock Lock Screen (#16)**: Hardened secure desktop capture with cross-adapter DXGI output fallback and a safe secure-desktop fallback path on hybrid-GPU laptops running in SYSTEM service mode.

## v1.2.0 (2026-12-10)

### Highlights
- **Razor-sharp 1440p60 / 4K60 text clarity & weak-network recovery**: Overhauled TailRTC pacing, congestion recovery, and post-scroll refinement across macOS and Windows. Cuts 1440p60 HEVC full p99 latency by 85% (17.2 ms vs. 113.0 ms), cuts 4K60 HEVC CPU usage by 50%, snaps dense text sharp within half a second of stopping, and keeps high-RTT / lossy links crisp and responsive.
- **Wake-on-LAN & Tailnet relay wake**: Wake sleeping machines on your LAN directly from the macOS/Windows panel, browser viewer, or `tailremote wake` CLI, automatically relaying magic packets through any online peer on the same network.
- **Self-contained Windows `TailOpus` (128 kbps) & `MiniQr`**: Replaced third-party `libopus` and `qrcodegen` with zero-dependency in-tree encoders for cleaner 128 kbps stereo audio and a leaner Windows host.
- **Folder drag-and-drop & instant clipboard transfer**: Drop full folders recursively with independent transfer jobs, live progress queue, and immediate remote clipboard upload.
- **Windows HDR-to-SDR tone-mapping**: Automatically captures Windows HDR desktops in FP16 and tone-maps to BT.709 SDR so colors stay accurate instead of washed out.
- **Chrome-first frameless Connect**: Clicking Connect on macOS or Windows now prioritizes Chrome (`--app` frameless window) for the best WebRTC hardware HEVC experience, falling back cleanly to Edge, Brave, or the system browser.

### Fixes
- **Non-US keyboards & dead keys**: Inject Windows Set-1 hardware scan codes and forward dead keys accurately across international layouts.
- **Windows reliability**: Skip background Tailscale peer discovery in LAN-only mode (#8), fix WGC `FrameArrivedHandler` COM marshaling (#10), accept Tailscale `/subproc` in non-elevated Serve checks (#11), and fix Win10 WGC stalls and cross-GPU readback.
- **Web & mobile viewer**: Click-to-expand top bar, 120s auto-reconnect across host reboots, iPad Safari pinch-zoom and Magic Keyboard cursor fixes, Android Chrome tab-switcher zoom preservation, English-only diagnostic telemetry, and hardened viewer state transitions.
- **macOS virtual displays & viewport scaling**: Retry virtual display activation cleanly and cap ScreenCaptureKit capture size to the viewer's physical display resolution.
- **Release integrity**: Added SLSA build-provenance attestations and pinned all release workflow actions to immutable commit SHAs.

## v1.1.0 (2026-12-08)

### Highlights
- **Both installers under 500 KB**: Offloaded DTLS/SRTP crypto to native OS libraries (`CommonCrypto`/`Security.framework` on macOS, Windows CNG on Windows), trimmed DTLS client code and unused dependencies, bringing both signed installers below 500 KB (macOS notarized `.dmg` 474 KB, Windows EV-signed `setup.exe` 484 KB, `TailRemote.exe` under 1 MB).
- **10-byte binary input protocol**: Replaced JSON on the high-frequency mouse, wheel, and keyboard DataChannel hot path with fixed-size binary frames (-92% payload size).
- **Streamlined zero-JSON CLI**: Removed `--json`, `devices`, and `open` (run `tailremote` with no arguments to open the window). `tailremote status` now expands version, displays, active sessions, and Tailnet peers in one plain-text view, and `tailremote update` upgrades in place.

### Fixes
- **Android Chrome + Retina macOS**: Probe and upgrade HEVC `level-id` so Android Chrome no longer clamps Retina Mac capture down to 922x598.
- **Windows audio**: Auto-reopen WASAPI loopback on `AUDCLNT_E_DEVICE_INVALIDATED` (display wake / resolution switch) and keep web Sound button state in sync.
- **macOS**: Fixed background Tailscale peer refresh flicker in LAN-only Direct Network mode (#8).
- **Windows**: Fixed physical display adapter resolution via CCD on hybrid-GPU laptops (#7).
- **Windows**: Direct-launch the user's default browser via `AssocQueryStringW(ASSOCF_IS_PROTOCOL)` to avoid the Windows 11 "Select an app to open this 'https' link" prompt with Firefox and other non-Chromium browsers.
- **macOS & Windows**: Added a brief grace window on wake / network switch so transient Tailscale blips do not flash disconnect errors.
- **Web**: Stripped dangling `<link rel="modulepreload">` tags from release bundles (eliminating console 404s on load).

## v1.0.2 (2026-12-07)

### Highlights
- **Instant sharp Frame 0 & overhauled congestion control**: 12 Mbps LAN startup with crisp idle keyframes on macOS, 72% lower P95 queue delay, and eliminated 4K semi-idle bitrate starvation.
- **Native image & rich HTML clipboard**: Preserved images and rich HTML across macOS, Windows, and web viewer paste without breaking remote clipboard ownership.
- **One-click "Copy for AI" troubleshooting**: Concise plain-language error cards across macOS, Windows, and web with a sanitized diagnostic bundle referencing `SKILL.md`.

### Fixes
- **macOS & Web**: Fixed >4K Retina codec negotiation so high-DPI displays no longer fall back to 720p.
- **Windows**: Fixed Tailscale Serve 403 errors for non-admin users via Win32 SCM status checks and `net.selfIps`.
- **Windows**: Restored the fullscreen button in Chromium `--app=` standalone windows and replaced raster badges with crisp Direct2D vectors.
- **macOS**: Handled stale `/usr/local/bin/tailscale` wrapper scripts cleanly.

## v1.0.1 (2026-12-07)

### Highlights
- **Lower end-to-end latency**: Decoupled A/V sync, 1 ms Windows capture/pacing, and split hover mouse movement onto an unreliable unordered DataChannel (`PR-SCTP`) to eliminate head-of-line blocking on lossy Wi-Fi.
- **Smarter large-file transfer pacing**: Dynamically throttles HTTP file uploads (`HTTPTransferPacer`) when TailRTC GCC detects congestion during an active desktop session, restoring full speed once clear.
- **Native image & file paste**: Browser `paste` event now handles images (including TIFF) and Finder/Explorer file paste cleanly.

### Fixes
- **Web**: Instant sharp recovery when returning to a backgrounded browser tab or macOS fullscreen Space.
- **macOS**: Fixed bottom-bar updater layout bounce and refreshed `latest.json` before retrying failed updates.

## v1.0.0 (2026-12-06)

### Highlights
- **Custom pure-C WebRTC engine (`TailRTC`)**: Hardware-accelerated HEVC/H.264 video (`VideoToolbox`, NVENC, AMF, QuickSync), Opus audio, congestion control, and data channels with zero `libwebrtc` dependency.
- **Zero-framework native hosts**: Pure AppKit + `Network.framework` (`TailHTTP`) on macOS (signed & notarized `.dmg`), and pure Win32/Direct2D + Winsock2 (`TailHTTP`) on Windows (GlobalSign EV-signed installer).
- **In-session hot display switching & virtual displays**: Native HiDPI virtual displays on headless Macs, 1-click signed virtual display driver on Windows, and seamless display switching without reconnecting.
- **Desktop & touch viewer**: Frameless desktop app window, GPU local cursor and touch dock on phones/tablets, 3-zone drag-and-drop file transfer, and optional Lock Screen / UAC unlock helper.
- **CLI & AI agent ready**: `tailremote` CLI and `SKILL.md`.
