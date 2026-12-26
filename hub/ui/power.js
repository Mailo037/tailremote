// Hosts report canonical network addresses, e.g. 192.168.1.0/24, in both status and discovery.
export async function hasWakeRoute(peer, action, local, others, probe) {
  if (!peer.canWake || !peer.mac || !peer.subnet) return false;
  if (action === 'shutdown' && /^(macos|darwin)$/i.test(peer.os)) return false;
  const matches = (card) => card?.subnet === peer.subnet && card.mac
    && card.mac.toLowerCase() !== peer.mac.toLowerCase();
  if (Array.isArray(local) && local.some(matches)) return true;

  // Discovery can be stale. Require a live status reply before relying on a relay.
  const relays = others.filter((other) => other.available !== false && matches(other));
  const results = await Promise.all(relays.map(async (other) => {
    try {
      const lan = await probe(other);
      return Array.isArray(lan) && lan.some(matches);
    } catch {
      return false;
    }
  }));
  return results.some(Boolean);
}
