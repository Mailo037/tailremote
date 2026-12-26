// Versions of the saved PCs, and what the Updates screen shows for each of them. No DOM.

/**
 * The fingerprint a Windows PC has in its LAN QR code, or an empty string. With it the app can reach
 * the PC without Tailscale, see HostLink.java.
 */
export function lanKey(url) {
  try {
    const u = new URL(url);
    return (u.protocol === 'http:' && /^\/T\/[0-9A-Z]{4,32}\.([0-9A-HJKMNP-TV-Z]{32})$/.exec(u.pathname)?.[1]) || '';
  } catch {
    return '';
  }
}

function parse(raw) {
  const match = /^v?(\d+)\.(\d+)(?:\.(\d+))?(?:[-+].*)?$/i.exec(String(raw || '').trim());
  return match ? [Number(match[1]), Number(match[2]), Number(match[3] || 0)] : null;
}

/** True when both versions are valid and `candidate` is the newer one. */
export function isNewerVersion(candidate, current) {
  const a = parse(candidate);
  const b = parse(current);
  if (!a || !b) return false;
  const i = a.findIndex((n, idx) => n !== b[idx]);
  return i >= 0 && a[i] > b[i];
}

/**
 * The version a PC can update to, or an empty string.
 * Its own update check may be hours old, so the newest version known here counts too.
 */
export function updateTarget(status, newest) {
  if (status?.state !== 'online') return '';
  const found = [status.updateAvailable, newest].find((v) => isNewerVersion(v, status.version));
  return found ? String(found).replace(/^v/i, '') : '';
}

const RUNNING = ['downloading', 'verifying', 'installing'];

/**
 * What the row of a PC shows: `{ key, vars, progress, canUpdate, accent, error }`. The texts under
 * `lan.` also need its name as `{name}`.
 * `updating` is true from the tap on Update until the PC runs the new version. It restarts in
 * between, so being offline is normal then.
 */
export function updateRow(host, status, newest, updating = false) {
  const online = status?.state === 'online';
  // A PC that is online but silent about its version may have changed since the last answer.
  const ver = status?.version || (online ? '' : host.version) || '';
  if (online && RUNNING.includes(status.updateState)) {
    const pct = Math.round(Math.max(0, Math.min(1, Number(status.updateProgress || 0))) * 100);
    return {
      key: 'update.' + status.updateState,
      vars: { ver: status.updateAvailable || newest || '', pct },
      progress: status.updateState === 'downloading' ? pct : null,
      accent: true,
    };
  }
  if (updating) return { key: online ? 'update.preparing' : 'update.restarting', accent: true };
  if (status?.state === 'checking') return { key: 'status.checking', accent: true };
  if (!online) return ver ? { key: 'updates.offline', vars: { ver }, error: true } : { key: 'status.offline', error: true };
  // In the local network a PC only tells its version to a phone that scanned its current QR code.
  if (!ver && /^https:/i.test(host.url)) return { key: 'status.online' };
  if (!ver) return { key: lanKey(host.url) ? 'lan.passcode' : 'lan.scan' };
  const target = updateTarget(status, newest);
  if (target) return { key: 'updates.available', vars: { ver, next: target }, canUpdate: true, accent: true };
  if (status.updateState === 'error') return { key: 'updates.error', vars: { ver }, error: true };
  return { key: newest ? 'updates.current' : 'updates.version', vars: { ver } };
}
