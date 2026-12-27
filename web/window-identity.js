// The name and icon the user gave this computer in their Hub. The Hub adds them to the address it
// opens (`#name=…&icon=…`), so the window title and the taskbar show the device. The fragment never
// reaches the host.

const STORAGE_KEY = 'tailremote.window';
const MAX_NAME = 80;
const MAX_ICON = 40000;
const PNG_PREFIX = 'data:image/png;base64,';

/** Reads the fragment. Anything but a name and a PNG is ignored. */
export function parseIdentity(hash) {
  const params = new URLSearchParams(String(hash || '').replace(/^#/, ''));
  const name = (params.get('name') || '').replace(/[\u0000-\u001f\u007f]/g, ' ').trim().slice(0, MAX_NAME).trim();
  const icon = params.get('icon') || '';
  return {
    name,
    icon: icon.length <= MAX_ICON && /^[\w+/]+={0,2}$/.test(icon) ? PNG_PREFIX + icon : '',
  };
}

export function windowTitle(identity, hostName, displayName = '') {
  return [identity?.name || hostName, displayName, 'TailRemote'].filter(Boolean).join(' · ');
}

/** Marks the title while the viewer wants Alt+Tab, the Windows key and the like. The Hub on Windows
 * looks for it (`hub/src-tauri/src/keys.rs`), so change both together. The mark is invisible. */
export function markTitle(title, wantsKeys) {
  const plain = title.replaceAll('\u200b', '');
  return wantsKeys ? plain + '\u200b' : plain;
}

/** Applies the icon and the first title. Kept for the tab, because the address changes later on. */
export function initWindowIdentity() {
  let identity = parseIdentity(location.hash);
  try {
    if (identity.name || identity.icon) {
      sessionStorage.setItem(STORAGE_KEY, location.hash);
    } else {
      identity = parseIdentity(sessionStorage.getItem(STORAGE_KEY));
    }
  } catch {}
  // The icon is long. It must not end up in the history or in copied error details.
  if (location.hash) history.replaceState(null, '', location.pathname + location.search);
  if (identity.name) document.title = windowTitle(identity);
  const link = document.querySelector('link[rel="icon"]');
  if (identity.icon && link) {
    link.type = 'image/png';
    link.href = identity.icon;
  }
  return identity;
}
