// Which PCs need Tailscale on this phone, and what the app says about it. No DOM.

/** Tailscale MagicDNS names and the 100.64.0.0/10 / fd7a:115c:a1e0::/48 address ranges. */
export function isTailnetUrl(url) {
  try {
    const host = new URL(url).hostname.toLowerCase();
    return host.endsWith('.ts.net')
      || /^100\.(?:6[4-9]|[7-9]\d|1[01]\d|12[0-7])\.\d+\.\d+$/.test(host)
      || host.startsWith('[fd7a:115c:a1e0:');
  } catch {
    return false;
  }
}

/** True when this phone surely has no Tailscale connection. `unknown` is not enough. */
export function isDisconnected(tailscale) {
  return tailscale?.state === 'off' || tailscale?.state === 'missing';
}

/**
 * True when nobody can say whether a PC is on, because this phone is not connected to Tailscale.
 * `reached` is true for a PC that answered without it, for example through a router in its network.
 */
export function needsTailscale(host, status, tailscale, reached = false) {
  return isDisconnected(tailscale) && !reached && status?.state !== 'online' && isTailnetUrl(host?.url);
}

const STATES = { on: 'ts.on', off: 'ts.off', missing: 'ts.missing' };

/**
 * What Devices shows: the card with the button when Tailscale is what is missing, otherwise the line
 * below the title. `chip` is the state in one word, red only when it keeps PCs unreachable.
 */
export function tailscaleNotice(tailscale, blocked, empty) {
  const key = STATES[tailscale?.state];
  if (!key) return { card: false, line: false, chip: null };
  const on = tailscale.state === 'on';
  const card = !on && (blocked || empty);
  return {
    card,
    // Without Tailscale and without a PC that needs it there is nothing to say.
    line: !card && tailscale.state !== 'missing',
    chip: { key, tone: on ? 'on' : blocked ? 'off' : '' },
  };
}
