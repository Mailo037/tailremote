// Turning PCs off and waking them again. No DOM.

const MAC = /^(?:[0-9a-f]{2}:){5}[0-9a-f]{2}$/i;
const IPV4 = /^(?:(?:25[0-5]|2[0-4]\d|1?\d?\d)(?:\.(?!$)|$)){4}$/;

/** The network cards of a PC as its status tells them, without anything unusable. */
export function readLan(raw) {
  if (!Array.isArray(raw)) return [];
  return raw
    .filter((card) => MAC.test(card?.mac) && IPV4.test(card.broadcast) && subnetKey(card.subnet))
    .slice(0, 4)
    .map(({ mac, broadcast, subnet }) => ({ mac, broadcast, subnet }));
}

function subnetKey(subnet) {
  const [ip, prefix, more] = String(subnet || '').split('/');
  const bits = Number(prefix);
  if (more !== undefined || !IPV4.test(ip) || !Number.isInteger(bits) || bits < 1 || bits > 30) return '';
  const address = ip.split('.').reduce((n, part) => n * 256 + Number(part), 0);
  return `${Math.floor(address / 2 ** (32 - bits))}/${bits}`;
}

/** Saved PCs that are online in the same network as `host`, so they can wake it when the phone cannot. */
export function wakeRelays(host, hosts, isOnline) {
  const wanted = new Set(readLan(host.lan).map((card) => subnetKey(card.subnet)));
  return hosts.filter((other) => other !== host && other.url !== host.url && /^https:/i.test(other.url)
    && isOnline(other) && readLan(other.lan).some((card) => wanted.has(subnetKey(card.subnet))));
}

/** Recheck possible relays. A PC saved under two addresses cannot wake itself. */
export async function hasWakeRoute(host, action, hosts, local, probe) {
  const cards = readLan(host.lan);
  if (!cards.length || (action === 'shutdown' && /^(macos|darwin)$/i.test(host.platform))) return false;
  if (local(cards)) return true;
  const macs = new Set(cards.map((card) => card.mac.toLowerCase()));
  const candidates = wakeRelays(host, hosts, () => true);
  const results = await Promise.all(candidates.map(async (other) => {
    const lan = readLan(await probe(other));
    if (lan.some((card) => macs.has(card.mac.toLowerCase()))) return false;
    return wakeRelays(host, [{ ...other, lan }], () => true).length > 0;
  }));
  return results.some(Boolean);
}

const TIMEOUT_MS = { sleep: 45 * 1000, shutdown: 2 * 60 * 1000, wake: 2 * 60 * 1000 };

export function startRun(action, now) {
  return { action, sent: false, missed: 0, until: now + TIMEOUT_MS[action] };
}

/** Counts one answer or silence of the PC. Returns `wait`, `done` or `late`. */
export function followRun(run, online, now) {
  if (!run.sent) return 'wait';
  run.missed = online ? 0 : run.missed + 1;
  // One lost answer is not enough to call a PC off.
  if (run.action === 'wake' ? online : run.missed >= 2) return 'done';
  return now > run.until ? 'late' : 'wait';
}
