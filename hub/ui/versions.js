// Version numbers as the Hub shows and compares them. Pure functions, no DOM.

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

/** `2.6.6` becomes `v2.6.6`. Anything that is not a version becomes an empty string. */
export function versionLabel(raw) {
  return parse(raw) ? `v${String(raw).trim().replace(/^v/i, '')}` : '';
}

/**
 * The version another device can update to, or an empty string.
 * Its own update check may be hours old, so the newest version known here counts too.
 */
export function peerUpdateTarget(info, newestKnown) {
  if (!info?.version) return '';
  return [info.available, newestKnown].find((v) => isNewerVersion(v, info.version)) || '';
}

const BUSY = ['downloading', 'verifying', 'installing'];

export function isUpdateRunning(phase) {
  return BUSY.includes(phase);
}

/** Reads the public part of another host's `/api/status`. */
export function readPeerStatus(json) {
  const update = json?.update || {};
  return {
    version: versionLabel(update.current).slice(1),
    available: versionLabel(update.available).slice(1),
    phase: typeof update.state === 'string' ? update.state : 'idle',
    progress: Math.max(0, Math.min(1, Number(update.progress) || 0)),
    error: typeof update.error === 'string' ? update.error : '',
    power: ['sleep', 'shutdown'].filter((action) => Array.isArray(json?.power) && json.power.includes(action)),
  };
}
