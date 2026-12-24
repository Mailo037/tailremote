// Differences between hosts that the UI has to know about. Pure functions, no DOM.

const EXPECTED_TAILSCALE_ERRORS = new Set([
  'Install Tailscale for Windows',
  'Connect to Tailscale',
  'Connect Tailscale to continue',
  'Tailscale is reconnecting',
]);

/** True for states the user fixes with the Tailscale button, not a real failure. */
export function isExpectedTailscaleError(err) {
  return EXPECTED_TAILSCALE_ERRORS.has(String(err || '').replace(/\.+$/, ''));
}

const HEX = /^#[0-9a-f]{6}$/i;

function isLight(hex) {
  const [r, g, b] = [1, 3, 5].map((i) => parseInt(hex.slice(i, i + 2), 16));
  return 0.299 * r + 0.587 * g + 0.114 * b > 140;
}

/** Maps an Omarchy theme to the tokens in style.css. A null value means "use the default". */
export function hostTheme(theme) {
  const color = (name) => (HEX.test(theme?.[name] || '') ? theme[name] : null);
  const bg = color('bg');
  const fg = color('fg');
  const accent = color('accent');
  const paired = bg && fg;
  const onBg = (pct) => (paired ? `color-mix(in srgb, ${fg} ${pct}%, ${bg})` : null);
  const text = (pct) => (paired ? `color-mix(in srgb, ${fg} ${pct}%, transparent)` : null);
  return {
    '--bg': paired ? bg : null,
    '--s1': paired ? color('surface') || onBg(6) : null,
    '--s2': onBg(12),
    '--s3': onBg(18),
    '--t1': paired ? fg : null,
    '--t2': text(72),
    '--t3': text(60),
    '--t4': text(22),
    '--accent': accent,
    '--accent-ink': accent ? (isLight(accent) ? '#101113' : '#f1f1f2') : null,
    '--accent-tint': accent ? `color-mix(in srgb, ${accent} 16%, transparent)` : null,
  };
}
