// The ways to reach another device, and which one to use. Pure functions, no DOM.
//
// Tailscale always works and is encrypted. The local network is a second way when both devices are
// in it and the other one has Direct Network turned on. It is only used where the user prefers it.

const STORAGE_PATHS = 'tailremote.hub.paths';

function parseIPv4(raw) {
  const match = /^(\d{1,3})\.(\d{1,3})\.(\d{1,3})\.(\d{1,3})$/.exec(String(raw || ''));
  const parts = match ? match.slice(1).map(Number) : [];
  return parts.length && parts.every((n) => n <= 255) ? parts : null;
}

function isPrivateIPv4(ip) {
  const parts = parseIPv4(ip);
  if (!parts) return false;
  const [a, b] = parts;
  return a === 10 || (a === 172 && b >= 16 && b <= 31) || (a === 192 && b === 168);
}

function readCards(cards) {
  return (Array.isArray(cards) ? cards : [])
    .filter((card) => card && isPrivateIPv4(card.ip) && typeof card.subnet === 'string' && card.subnet)
    .map(({ ip, subnet }) => ({ ip, subnet }));
}

/** Reads the network part of another host's public `/api/status`. */
export function readPeerNetwork(json) {
  const direct = json?.direct || {};
  const port = Number(direct.port);
  const addresses = Array.isArray(direct.addresses) ? direct.addresses : [];
  return {
    direct: direct.enabled === true,
    port: Number.isInteger(port) && port >= 1024 && port <= 65535 ? port : 0,
    addresses: addresses.map((item) => item?.address).filter(isPrivateIPv4),
    cards: readCards(json?.lan),
  };
}

/**
 * The addresses of another device in a network this computer is in as well. Virtual networks often
 * have the same address on every computer, so an address of this one never counts.
 */
export function lanAddresses(network, localCards) {
  if (!network?.direct || !network.port) return [];
  const local = readCards(localCards);
  const own = new Set(local.map((card) => card.ip));
  const shared = new Set(local.map((card) => card.subnet));
  return network.cards
    .filter((card) => shared.has(card.subnet) && !own.has(card.ip) && network.addresses.includes(card.ip))
    .map((card) => card.ip);
}

/**
 * What is known about the internet connection a device is behind, after a new measurement. Tailscale
 * switches between IPv4 and IPv6 and does not always say, so the last answer of each kind is kept.
 */
export function rememberSites(known, tailscale) {
  if (tailscale?.route === 'lan') return {};
  const site = tailscale?.site;
  if (!site) return known || {};
  const kind = site.includes(':') ? 'v6' : 'v4';
  // Another address of the same kind: the device may have moved, so the rest is old as well.
  return known?.[kind] && known[kind] !== site ? { [kind]: site } : { ...known, [kind]: site };
}

/**
 * Pairs of other devices that share a local network this computer is not in. Many routers use the
 * same subnet, so both also have to be behind the same internet connection.
 * `devices` are `{ key, network, sites }`. A device is linked once, to the last one before it.
 */
export function sharedNetworks(devices) {
  const together = (a, b) =>
    ['v4', 'v6'].some((kind) => a.sites?.[kind] && a.sites[kind] === b.sites?.[kind])
    && (a.network?.cards || []).some((x) => (b.network?.cards || []).some((y) => x.subnet === y.subnet && x.ip !== y.ip));
  return devices.flatMap((device, i) => {
    const other = devices.slice(0, i).findLast((before) => together(before, device));
    return other ? [{ from: other.key, to: device.key }] : [];
  });
}

/** Reads another host's `/api/paths`: device name -> `{ tailscale, lan, preferred }` with times in ms. */
export function readPeerPaths(json) {
  const time = (ms) => (Number.isFinite(ms) && ms > 0 && ms < 60000 ? ms : null);
  const rows = (Array.isArray(json?.paths) ? json.paths : []).filter((row) => typeof row?.dns === 'string');
  return new Map(rows.map((row) => [row.dns, {
    tailscale: time(row.tailscale),
    lan: time(row.lan),
    direct: row.direct === true,
    preferred: row.preferred === 'lan' ? 'lan' : 'tailscale',
  }]));
}

/** The computers without Tailscale that another host sees in its local network, from its `/api/paths`. */
export function readNearby(json) {
  return (Array.isArray(json?.nearby) ? json.nearby : [])
    .filter((row) => /^[0-9a-f]{16}$/.test(row?.id) && typeof row.name === 'string' && row.name && row.lan > 0)
    .slice(0, 16)
    .map(({ id, name, lan, url }) => ({ id, name: name.slice(0, 128), ms: lan, url: /^http:\/\/[\d.]+:\d+$/.test(url) ? url : '' }));
}

/**
 * One entry for each computer without Tailscale: `{ id, name, ms, url, relay }`. `reports` are
 * `{ key, nearby }`, where an empty key is this computer. Without a detour is best, then the shortest way.
 */
export function mergeNearby(reports) {
  const found = new Map();
  for (const { key, nearby } of reports) {
    for (const device of nearby || []) {
      const known = found.get(device.id);
      if (known && (!known.relay || (key && known.ms <= device.ms))) continue;
      found.set(device.id, { ...device, relay: key });
    }
  }
  return [...found.values()].sort((a, b) => a.name.localeCompare(b.name));
}

/** A LAN announcement is the same device when a Tailscale peer has the same name. */
export function withoutKnownDevices(nearby, peers) {
  const known = new Set((peers || [])
    .map((peer) => String(peer?.name || '').trim().toLocaleLowerCase())
    .filter(Boolean));
  return (nearby || []).filter((device) => !known.has(String(device?.name || '').trim().toLocaleLowerCase()));
}

/**
 * The two ways between two other devices: `{ id, ms, used, dead }`. `told` is what one of them measured,
 * or nothing if neither can. Then the way they use is unknown. `reachable` says that both answer over
 * Tailscale.
 */
export function linkPaths(told, reachable) {
  const lan = { id: 'lan', ms: told?.lan ?? null, used: false, dead: false };
  const tailscale = { id: 'tailscale', ms: told?.tailscale ?? null, used: false, dead: Boolean(told) && !told.tailscale };
  if (told) {
    const overLan = told.preferred === 'lan' && told.direct && Boolean(told.lan);
    lan.used = overLan;
    tailscale.used = !overLan && !tailscale.dead;
  }
  return told || reachable ? [lan, tailscale] : [lan];
}

const SAMPLES = 6;
/** LAN is not encrypted by Tailscale, so it has to be worth it. Then it stays while it is any faster. */
const LAN_GAIN_MS = 3;
const LAN_KEEP_MS = 1;

/** The last measurements of a device with the newest one at the end. */
export function addSample(samples, measured) {
  const time = (path) => (Number.isFinite(path?.ms) ? path.ms : null);
  return [...(samples || []), { lan: time(measured?.lan), tailscale: time(measured?.tailscale) }].slice(-SAMPLES);
}

/** The steadier path, or the faster one if both always answer. `current` is the one used until now. */
export function autoPath(samples, current = 'tailscale') {
  const last = samples?.at(-1);
  if (!last?.lan) return 'tailscale';
  if (!last.tailscale) return 'lan';
  const missed = (id) => samples.filter((sample) => sample[id] === null).length;
  if (missed('lan') !== missed('tailscale')) return missed('lan') < missed('tailscale') ? 'lan' : 'tailscale';
  const middle = (id) => {
    const times = samples.map((sample) => sample[id]).filter((ms) => ms !== null).sort((x, y) => x - y);
    return times[Math.floor((times.length - 1) / 2)];
  };
  const [lan, tailscale] = [middle('lan'), middle('tailscale')];
  if (current === 'lan') return tailscale - lan > LAN_KEEP_MS ? 'lan' : 'tailscale';
  return tailscale - lan > LAN_GAIN_MS && lan < tailscale * 0.75 ? 'lan' : 'tailscale';
}

/**
 * The path a connection takes: the preferred one, or Tailscale while the local network does not
 * answer. `auto` is what `autoPath` chose, for devices where the user leaves it to TailRemote.
 */
export function usedPath(preferred, measured, auto) {
  return (preferred === 'auto' ? auto : preferred) === 'lan' && measured?.lan ? 'lan' : 'tailscale';
}

export function lanUrl(lan) {
  return isPrivateIPv4(lan?.ip) && Number.isInteger(lan.port) ? `http://${lan.ip}:${lan.port}/` : '';
}

export function loadPreferred() {
  try {
    const saved = JSON.parse(localStorage.getItem(STORAGE_PATHS) || '{}');
    return new Map(Object.entries(saved).filter(([, path]) => path === 'lan' || path === 'auto'));
  } catch {
    return new Map();
  }
}

/** Only devices with another choice than Tailscale are stored. */
export function savePreferred(preferred) {
  try {
    localStorage.setItem(STORAGE_PATHS, JSON.stringify(Object.fromEntries(preferred)));
  } catch {}
}

/** Places devices around this computer, as fractions of the free space from the middle (-1 to 1). */
export function ringPosition(index, count) {
  if (count < 1) return { x: 0, y: 0 };
  // Two rings keep many devices from covering each other.
  const outer = count > 12 ? Math.ceil(count * 0.6) : count;
  const inner = index >= outer;
  const size = inner ? count - outer : outer;
  const slot = inner ? index - outer : index;
  // An even number starts between the axes, where the lines have the most room.
  const start = size % 2 || size === 2 ? 0 : Math.PI / size;
  const even = start + (slot * 2 * Math.PI) / size;
  // Labels are wide, so lines closer to the horizontal have more room for them.
  const angle = even - 0.2 * Math.sin(2 * even);
  // Rounder than a rectangle, but it still uses the corners.
  const radius = (inner ? 0.55 : 1) / (Math.cos(angle) ** 4 + Math.sin(angle) ** 4) ** 0.25;
  return { x: Math.cos(angle) * radius, y: Math.sin(angle) * radius };
}

/** Where a line with this direction leaves a box around its start, as a share of the line. */
function exitShare(dx, dy, width, height) {
  return Math.min(dx ? width / 2 / Math.abs(dx) : Infinity, dy ? height / 2 / Math.abs(dy) : Infinity, 0.5);
}

/** The middle of the visible part of a line between two boxes, as a share of the line. */
export function visibleMiddle(dx, dy, from, to) {
  return (exitShare(dx, dy, from.w, from.h) + 1 - exitShare(dx, dy, to.w, to.h)) / 2;
}

/**
 * How far two parallel lines have to bend away from the straight one, so that their labels in the
 * middle do not touch. `dx` and `dy` are the direction of the line.
 */
export function labelSpread(dx, dy, width, height, gap = 6) {
  const length = Math.hypot(dx, dy) || 1;
  const nx = Math.abs(dy / length);
  const ny = Math.abs(dx / length);
  return Math.min(nx ? (width + gap) / (2 * nx) : Infinity, ny ? (height + gap) / (2 * ny) : Infinity);
}
