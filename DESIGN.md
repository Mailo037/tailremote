# TailRemote Design System

## Design Language

- **Feel**: Dark, calm, spacious remote desktop chrome that stays out of the way of the remote screen. Near-black surfaces with one muted blue accent.
- **Surface**: Flat solid surfaces (`--s1`, `--s2`, `--s3`) over `#0e0e0f`. Controls stand out by surface step and spacing, never by drop shadows, frosted glass blur, or bright outlines.
- **Shape**: One primary corner radius (`--radius: 16px`), one parallel nested radius (`--inner: 10px` inside `6px`-padded containers), and one small radius (`--radius-sm: 6px`) for tiny controls and badges. `50%` only for status dots and spinners. When the toolbar docks flush to a viewport corner, only the free corner stays rounded (`--radius`).
- **Colour**: Fixed neutral dark grey/black scale (`#0e0e0f` / `#1a1a1c` / `#27272a` / `#343438`), one text ink (`#f1f1f2`) at four strengths (`100% / 72% / 60% / 22%`), one muted blue accent (`#8fb4e8`) reserved for active states and primary actions, and semantic red (`#e5686a`) reserved for destructive actions, errors, and offline devices in the Android app.
- **Type**: Clean system sans-serif stack (`14px` toolbar, `14.5px` row/field labels, `12.5px` metadata), tabular numerals for resolutions and metrics, sentence case throughout, no ALL-CAPS labels.
- **Motion**: `150–260ms` `cubic-bezier(0.22, 1, 0.36, 1)` for panels, docking snaps, and reveals; `180ms` blur cross-fade for icon state swaps. Under `prefers-reduced-motion: reduce`, transitions fall back to quick opacity fades without movement or blur.
- **Signature**: A spacious floating toolbar that can be freely dragged across the viewport and snapped cleanly into any screen corner (flush corner geometry) or centered edge, with panels and auto-hide handle dynamically anchored to it.
- **Never**: Pill (`999px`) buttons or badges, backdrop-filter glass blur, drop shadows, decorative gradients, outlines around cards/buttons, dead helper text lines, native `<select>` popups, or the tooltips of the system.

## Visual Preferences

- **Corners**: Rounded (`--radius: 16px`, `--inner: 10px`, `--radius-sm: 6px`).
- **Icons**: Custom rounded `16x16` SVGs with `stroke-linecap="round"`, `stroke-linejoin="round"`, and a half-filled (`fill-opacity: 0.28`) treatment in the toolbar. See [docs/ICONS.md](docs/ICONS.md).
- **Density**: Spacious (`40px` desktop toolbar buttons, `44px` touch targets, `16px` panel padding and section gaps).

## Tooltips

Set `title` as usual: `tooltip.js` shows it on `--s3` with `--radius-sm`, below the element or above it if there is no room, and at the right in the sidebar of the Hub. It stays away when the element already shows the same text.

## Design Tokens

| Token | Value | Usage |
| :--- | :--- | :--- |
| `--bg` | `#0e0e0f` | Viewport backdrop, recessed segmented tracks, input fields |
| `--s1` | `#1a1a1c` | Floating toolbar, dialogs, connection card, transfer queue, toasts, docks |
| `--s2` | `#27272a` | Hover surfaces, active list rows, secondary buttons, custom select triggers |
| `--s3` | `#343438` | Active toolbar items, active segmented options, subtle input borders |
| `--t1` | `#f1f1f2` | Primary text and active labels |
| `--t2` | `rgb(241 241 242 / 0.72)` | Secondary labels, inactive toolbar buttons |
| `--t3` | `rgb(241 241 242 / 0.60)` | Metadata, resolutions, diagnostic readouts |
| `--t4` | `rgb(241 241 242 / 0.22)` | Disabled chrome and subtle tracks |
| `--accent` | `#8fb4e8` | Active icons, active display title, primary buttons, spinner arc |
| `--accent-ink` | `#101113` | High-contrast label text on `--accent` primary buttons |
| `--accent-tint` | `rgb(143 180 232 / 0.16)` | Subtle accent fill for snap preview and selected states |
| `--danger` | `#e5686a` | Destructive actions (remove virtual display, cancel) and error text |
| `--danger-tint` | `rgb(229 104 106 / 0.16)` | Hover fill for destructive buttons and context menu actions |
| `--radius` | `16px` | Toolbar, dialogs, cards, context menus, docks, transfer queue, toasts |
| `--inner` | `10px` | Nested buttons, rows, inputs, selects, segmented tracks |
| `--radius-sm` | `6px` | Segmented buttons, keycaps, tiny badges, small icon buttons |
| `--gap` | `16px` | Panel padding and major group spacing |
| `--ease` | `cubic-bezier(0.22, 1, 0.36, 1)` | Standard motion curve |

## Movable & Dockable Toolbar

- **Default**: Floating `top-center` (`16px` top inset, `--radius` on all four corners).
- **Snap Targets**:
  - `top-center` / `bottom-center`: Floating centered (`16px` vertical edge inset, all corners `--radius`).
  - `top-left` / `top-right` / `bottom-left` / `bottom-right`: Flush to the corner (`0` inset on touching edges, only the single inner corner uses `--radius`).
  - `free`: Any other dropped coordinate clamped within the viewport (`12px` margin, all corners `--radius`).
- **Interactions**:
  - Drag via the left grip handle (`#toolbarDragHandle`) or empty toolbar chrome.
  - Double-click the grip handle to reset to `top-center`.
  - Right-click the toolbar (or long-press on touch) for quick docking presets and pin toggle.
  - Both `#panel` and `#revealBar` dynamically anchor to the current toolbar position so popovers never clip off-screen and auto-hide reveals from the docked edge.
- **Persistence**: Stored in `localStorage` under `tailremote.toolbarPos`.

## Panels, Loading Screen & Disconnect

- A panel is built like one group in the Hub: a title (`15px`), then rows of `48px` (`56px` on touch) divided by `--s2` lines, with plain `18px` icons. On/off options are switches with a `--t1` track and a dark knob; a segmented control is only for a choice between named options.
- The active display has an accent icon, not a filled row.
- The connection card has the logo, what happens now, a spinner, and a small X in one row. The X closes the viewer and is always there. Text buttons are compact, right-aligned, and carry an icon.
- The access token field has a key icon in front and an arrow button inside it. It has no outline and no filled button: focus brightens the key, the arrow turns accent once there is text, and a wrong token turns the key red with the reason below.
- **Disconnect** is the last toolbar button, in `--danger`. In the Android app it returns to the device list, in a Hub window it closes the window, and in a browser tab it ends the session and offers Reconnect.
- On phones the stream mode is an icon, and the toolbar buttons shrink before the bar gets wider than the screen.

## Windows Host Window (`windows/panel/`)

- Uses the same surfaces, radii, and text levels as the web viewer.
- The Tailscale and LAN / VPN cards share one grid: `40px` icon tile, title and subtitle column, `34px` controls, `88px` QR code with `16px` insets.
- Device rows are `60px` high. The hover surface keeps an even `6px` gap to the card edge and to the next row, with `10px` around the icon tile and the action button inside it.
- The Tailscale card always shows the Tailscale state next to the PC name. When it is off, signed out, or missing, the link and QR code give way to one accent-filled button that fixes it. An accent fill means the user has to act before things work; at most one such button is visible, and it turns neutral while the action runs.
- Viewer access is a page, not a menu: it replaces the main content below the titlebar and has a back button (Esc also works). New connections use one segmented control; each viewer row has its own full control / view only switch and a red remove button. A waiting row uses the same switch with nothing selected. Remove first swaps the row to Disconnect (may return) and Block (stays out until unblocked); blocked devices are listed below with an Unblock button. A waiting request shows an accent dot on the row and on the titlebar button.
- Menu items carry a `16px` icon from the shared set in `PanelPeerEdit.cpp`.
- Every device has a menu (three dots, right-click, or menu key) with the row action, copy link, and edit. Names and icons are stored per user on this PC; the icon set matches `android/assets/launcher.js`.
- Buttons, device icons, the logo tile, and signal bars stay neutral (`--s2` / `--s3` fills with `--t1` glyphs and text).
- The accent marks only what is selected or connected right now: the device controlling this PC, the connected status dot, and check marks. Switched-on toggles use a `--t1` track with a dark knob. It is also used for the available-update badge and the keyboard focus ring.

## Desktop Hub (`hub/ui/`)

- A sidebar on the left holds the pages (Share, Devices, Access, Notifications, Settings, Info), with the sharing status and version at the bottom. It is `200px` wide and shrinks to a `52px` icon rail in narrow windows, or when the user collapses it with the button beside the page title (`Ctrl+B`, `Cmd+B` on macOS). New options go to a page, not into popups.
- Three levels, in this order: the page title (`18px`), section titles (`13.5px`, bold), and groups. A group is one `--s1` surface with `--radius` that holds rows of at least `44px` with `2px` above and below, divided by `--s2` lines. Do not put a group into a group.
- Icons stand on their own: a plain glyph in the text colour, never on a filled tile. The one exception is the taskbar icon of a viewer window: a white glyph on the blue tile of the logo, so it stands out on light and dark taskbars.
- Buttons with a text carry a small icon in front of it. Only plain ways out (Cancel, Close, Skip) have none.
- Addresses and QR codes of this computer, and the addresses of connected and blocked devices, are blurred until they are pressed (`secret.js`). One press shows them, the next one hides them. They are also blurred again after the page changes or the window is hidden. A button beside **Copy Link** enlarges the QR code. A device that waits for access is always readable.
- The language menu shows a flag before every language. The flags are drawn in `hub/ui/flags.js`, because Windows has no flag emojis.
- An approval prompt of another PC opens its own `380px` window in the bottom right corner. It shows a picture of the prompt, then the field, then Deny and Allow. It never takes the focus by itself.
- Devices can be shown as a list or as a map. The map is one `--s1` surface with this computer in the middle and the others floating around it, on `--s2` nodes that can be dragged. Every path is a line with its latency: solid for the one in use, dotted for the other, accent while that device controls this PC. The lines of the selected device are thicker and brighter and lie above the others, which step back. Nothing on the map covers or cuts off a text: boxes make room for each other, names wrap, and a full map grows. Dragging beside the devices turns the map. A computer without Tailscale hangs on the device it is reached through, with one LAN line, and can be hidden. Two other devices in one network have the same two lines between them, only without a click. Clicking a path prefers it, clicking a device opens its rows below the map. The paths there are in the order they are tried: the preferred one is at the top, and dragging the other one above it prefers that one. Nothing floats under `prefers-reduced-motion` or while the window is not focused.
- Sleep and Shut down sit at the end of the device menu, below a gap. Shut down is red and asks once more in the same place. The row then says what happens until the device is really off or on.
- The selected page has an `--s2` fill. An accent dot marks a page that needs attention: a waiting request on Access, an update on Info.
- Every device has one main action, on its button and on a double click of its row or its node on the map: **Connect**, or **Wake and connect** while it is off. The button says **Connecting…** until the new window is in front. **Wake** alone is in the device menu. Selecting a map node opens its details in a draggable bottom sheet with its own scroll area.
- When Devices has nothing to list because the host or Tailscale is off, the button that fixes it is right there.
- Devices shows the version of every other device and its update button in the same row. The update of this PC is in Settings.

## Android App (`android/assets/`)

- Status is plain italic text in its colour, without a dot, box, or fill: `--accent` for online and for everything that works or is in progress, `--danger` for offline and failed, `--t3` for neutral. A status that just changed blinks a few times, except under `prefers-reduced-motion`. Toasts use the same colours.
- Three screens behind a bottom tab bar: Devices (saved devices, QR scan, add), Requests (approval prompts of the PCs and their notifications), and Settings (Tailscale, auto-connect, sharing this screen, language, the update of this app). A PC with an update has a small accent badge on its icon, and the update is in its menu. New options go to Settings, not to the device list.
- Uses touch-sized cards instead of the Hub's compact rows: one list card with `56px` rows, plain `20px` icons without a filled tile, `--t1` switches with a dark knob, and the same icon shapes as `hub/ui/icons.js`. Touch targets stay at `40–44px`, and menus and forms open as bottom sheets instead of popups.
- The tab bar looks like a segmented control: solid `--s2` track that floats above the content, which stays visible around it, `--s3` active tab, the icon above its label. An accent dot on Requests means a PC is asking, on Settings that a newer version of the app is available.
- Swiping sideways changes the screen. The page follows the finger. On a device row it opens the actions of that row instead: Edit and Remove on the left, Info and Connect or Wake up on the right. An open row stays open while PCs answer, and closes with a tap anywhere else.
- Pulling down at the top refreshes, on every screen. The top bar stays where it is; only the content below it moves.
- **Info** in the device menu opens a page about one PC: status, last connection, system, processor, memory, storage, battery, Stay awake, and Tailscale. It says whether the Tailscale version is enough, and has a separate button to update it. Values the PC does not report are left out.
- Main actions such as Connect, Wake up, and Update have an icon in front of their label.
- The add button at the top of Devices is filled with the accent.
- An open prompt is a card with the same order as in the Hub: title, picture, field, note, then Deny and Allow. It opens the Requests screen by itself. The code is never kept, neither in the page nor on the phone.
- Notifications carry no picture and no reply field, because they can show up on the lock screen. Tapping one opens Requests.
- Online devices show a Connect button; tapping the row always connects. Offline devices only dim their icon.
- A PC saved from its LAN / VPN QR code can do the same as one reached through Tailscale. When the QR code is old or missing its key, the row says to scan it again.
- Devices always says in one place whether the phone is connected to Tailscale: in a small line below the title, or, when it is off or missing and a saved device needs it (or none is saved yet), in a card with the button that fixes it.
- Without Tailscale nobody knows whether a PC is on. It then says **Needs Tailscale** in `--t3`, never Offline. Tapping it offers to open Tailscale, and the PC opens by itself once it answers.
- The device list comes before the network map.
- An offline PC shows **Wake up** in its row where an online one shows Connect. Sleep and Shut down form their own group in the menu, above Remove.
- **Share this screen** is one card marked as Beta. While it runs it lists every address of the phone and the code, and shows who is watching. Stop sharing is red. Its notification has the same Stop.
- When a PC asks for the screen, the open app goes straight to the question of Android and names the PC in a toast. With the app closed there is one notification with Decline and Share.
- Sheets end at the edge of the screen and keep their buttons above the navigation bar of Android.
- Android Back closes an open sheet, menu, or Info page first, then returns to Devices, then leaves the app.

## Exceptions & Reasons

- **Tab bar of the Android app**: The bar and its active tab are fully round (`999px`). It is the only pill in TailRemote, because it floats above the content instead of being part of it.
- **System font stack**: TailRemote ships a ~0.5 MB native host binary across macOS, Windows, and Linux. Embedding font files directly would noticeably inflate the host binary, so the web viewer uses the native platform sans-serif stack (`-apple-system, BlinkMacSystemFont, 'SF Pro Text', 'Segoe UI', system-ui, sans-serif`) with zero runtime network font fetches.
- **Remote desktop cursor & touch mouse dock**: The virtual touch mouse silhouette (`#mouseDock`) uses ergonomic clip-paths for left/right mouse keys while adopting the flat `--s1`/`--s2`/`--accent` token palette.
- **Scroll-edge fade mask**: Only functional gradient allowed; applied dynamically on scrolling containers (`dialog`, transfer queue, release notes, custom dropdown menus) when overflow exists.
