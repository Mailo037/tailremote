# Icons

All icons are our own SVGs. Do not add an icon library.

## Rules

- Draw on a `16x16` grid (`viewBox="0 0 16 16"`) and keep about `2px` of space to the edge.
- Use lines with round ends and round corners (`stroke-linecap="round"`, `stroke-linejoin="round"`) in `currentColor`. The style sheet sets the line width, not the icon.
- Fill the main shape lightly with the same colour. In the Hub and the Android app, the class `iconFill` does that. Small parts such as dots are solid.
- An icon stands on its own, never on a filled tile or in a circle. The one exception is the taskbar icon of a viewer window, see [DESIGN.md](../DESIGN.md).
- When a button changes its icon, blend the old one out and the new one in.
- An icon without a text next to it needs an `aria-label`.

## Where they are

| File | Icons |
| :--- | :--- |
| `hub/ui/icons.js` | Devices and controls of the desktop window |
| `android/assets/launcher.js` | The same shapes for the Android app, plus the ones only a phone needs |
| `windows/panel/PanelPeerEdit.cpp` | Devices and menus of the Windows window |
| `web/index.html` and the modules in `web/` | The viewer |

A shape that exists in more than one place looks the same everywhere, so change all of them together. Put a new icon next to the others at the same size and compare line width, corners and visual weight before you keep it.
