# TailRemote Agent Guidelines

## Project Overview

TailRemote is a lightweight (~0.5 MB) native remote desktop host for macOS, Windows, and Linux (Wayland) paired with a zero-dependency vanilla ES module web viewer in `web/`.

- **Visual Design System**: See [DESIGN.md](DESIGN.md). Always follow its token palette, corner radii, icon treatment, motion rules, and anti-clutter rules when editing `web/`.
- **Build, Packaging & Testing**: See [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md). Keep [README.md](README.md) focused on the product description for end users.

## Web Viewer Architecture (`web/`)

Keep the web viewer zero-dependency (no runtime CDN assets, no npm runtime bundles) and modular:

- `web/style.css` — Single source of design tokens and styles. Use tokens (`--bg`, `--s1`..`--s3`, `--t1`..`--t4`, `--accent`, `--danger`, `--radius`, `--inner`, `--radius-sm`), never hardcode one-off colours or extra radii.
- `web/toolbar-dock.js` — Movable and dockable toolbar positioning, snap targets, persistence, `#revealBar` syncing, and dynamic `#panel` anchoring.
- `web/ui-controls.js` — Shared base UI primitives: custom select dropdown (synced with a visually hidden native `<select>` for accessibility and smoke tests), right-click / mobile long-press context menu, and scroll-edge fade observer.
- `web/panels.js`, `web/panel-stream.js`, `web/display-mode.js`, `web/display-switcher.js` — Display, stream, and host update panels built on the shared controls.
- `web/overlay.js`, `web/i18n.js` — Connection/auth overlay, HUD stats, and localization packs (`web/i18n/*.json`).

## UI & Consistency Rules

- **English by default** in code, docs, and `EN_DICT` in `web/i18n.js`. Keep all 8 locale packs in `web/i18n/` in sync and update `I18N_VERSION` whenever a locale pack changes.
- **No native dropdowns or context menus** on app chrome; use `enhanceSelect()` and `attachContextMenu()` from `web/ui-controls.js`.
- **Smooth transitions**: Fade/slide panels, blur-fade icon state swaps, and respect `prefers-reduced-motion: reduce`.
- **Destructive actions are red** (`--danger`), separated from safe actions.

## Verification Checklist

Run these checks before committing web viewer changes:

1. `node --test tests/*.test.mjs` — JavaScript unit tests.
2. `python scripts/minify-web.py --check` — Validates JS/CSS/HTML minification, `calc()` spacing, `modulepreload` entries, and `I18N_VERSION` hash.
3. `python tests/web_smoke.py` — End-to-end headless Chrome smoke test against the minified web bundle.
