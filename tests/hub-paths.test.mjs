import test from 'node:test';
import assert from 'node:assert/strict';
import { addSample, autoPath, labelSpread, lanAddresses, lanUrl, linkPaths, mergeNearby, readNearby, readPeerNetwork, readPeerPaths, rememberSites, ringPosition, sharedNetworks, usedPath, visibleMiddle, withoutKnownDevices } from '../hub/ui/paths.js';
import { controlPoint, layoutMap, turnPlace } from '../hub/ui/map-layout.js';

const card = (ip, subnet) => ({ mac: 'aa:bb:cc:dd:ee:ff', ip, broadcast: '', subnet });
const status = (patch = {}) => ({
  direct: { enabled: true, port: 7444, addresses: [{ address: '192.168.1.7' }, { address: '172.17.0.1' }, { address: '100.64.0.2' }] },
  lan: [card('192.168.1.7', '192.168.1.0/24'), card('172.17.0.1', '172.17.0.0/16')],
  ...patch,
});

test('a device in the same network is offered through it', () => {
  const local = [card('192.168.1.2', '192.168.1.0/24')];
  assert.deepEqual(lanAddresses(readPeerNetwork(status()), local), ['192.168.1.7']);
  assert.deepEqual(lanAddresses(readPeerNetwork(status()), [card('192.168.2.2', '192.168.2.0/24')]), []);
  assert.deepEqual(lanAddresses(readPeerNetwork(status()), undefined), []);
  assert.deepEqual(lanAddresses(undefined, local), []);
});

test('an address this computer has as well is never another device', () => {
  const local = [card('172.17.0.1', '172.17.0.0/16')];
  assert.deepEqual(lanAddresses(readPeerNetwork(status()), local), []);
});

test('Direct Network has to be on', () => {
  const local = [card('192.168.1.2', '192.168.1.0/24')];
  const off = readPeerNetwork(status({ direct: { ...status().direct, enabled: false } }));
  assert.deepEqual(lanAddresses(off, local), []);
});

test('another host cannot send odd addresses into the Hub', () => {
  assert.deepEqual(readPeerNetwork(null), { direct: false, port: 0, addresses: [], cards: [] });
  const odd = readPeerNetwork({
    direct: { enabled: 'yes', port: '80', addresses: [null, { address: '8.8.8.8' }, { address: '192.168.1.7/x' }, { address: '192.168.1.999' }] },
    lan: [null, card('evil.example', '192.168.1.0/24'), card('192.168.1.7', '')],
  });
  assert.deepEqual(odd, { direct: false, port: 0, addresses: [], cards: [] });
  assert.equal(lanUrl({ ip: '192.168.1.7', port: 7444 }), 'http://192.168.1.7:7444/');
  assert.equal(lanUrl({ ip: 'evil.example', port: 7444 }), '');
});

test('two other devices in one network are linked', () => {
  const device = (key, ip, site, subnet = '192.168.178.0/24') => ({
    key, network: readPeerNetwork({ lan: [card(ip, subnet)] }), sites: rememberSites(undefined, { route: 'direct', site }),
  });
  const a = device('a', '192.168.178.52', '203.0.113.4');
  const b = device('b', '192.168.178.83', '203.0.113.4');
  assert.deepEqual(sharedNetworks([a, b]), [{ from: 'a', to: 'b' }]);
  assert.deepEqual(sharedNetworks([a, b, device('c', '192.168.178.9', '203.0.113.4')]), [{ from: 'a', to: 'b' }, { from: 'b', to: 'c' }]);
  // The same subnet in another home, another subnet in the same home, a virtual network, nothing known.
  assert.deepEqual(sharedNetworks([a, device('c', '192.168.178.83', '203.0.113.9')]), []);
  assert.deepEqual(sharedNetworks([a, device('c', '192.168.5.2', '203.0.113.4', '192.168.5.0/24')]), []);
  assert.deepEqual(sharedNetworks([a, device('c', '192.168.178.52', '203.0.113.4')]), []);
  assert.deepEqual(sharedNetworks([a, device('c', '192.168.178.83', undefined), { key: 'd' }]), []);
});

test('the internet connection of a device is remembered until it moves', () => {
  let sites = rememberSites(undefined, { route: 'direct', site: '203.0.113.4' });
  sites = rememberSites(sites, { route: 'direct', site: '2001:db8:1:2::/64' });
  assert.deepEqual(sites, { v4: '203.0.113.4', v6: '2001:db8:1:2::/64' });
  assert.deepEqual(rememberSites(sites, { route: 'relay:fra', site: null }), sites);
  assert.deepEqual(rememberSites(sites, null), sites);
  assert.deepEqual(rememberSites(sites, { route: 'direct', site: '203.0.113.9' }), { v4: '203.0.113.9' });
  assert.deepEqual(rememberSites(sites, { route: 'lan', site: null }), {});
});

test('the local network is only used where it is preferred and answers', () => {
  const lan = { ip: '192.168.1.7', port: 7444, ms: 1 };
  assert.equal(usedPath('lan', { lan }), 'lan');
  assert.equal(usedPath('lan', { lan: null }), 'tailscale');
  assert.equal(usedPath('lan', undefined), 'tailscale');
  assert.equal(usedPath(undefined, { lan }), 'tailscale');
});

test('devices around this computer do not share a place', () => {
  for (const count of [1, 2, 3, 8, 9, 20]) {
    const places = Array.from({ length: count }, (_, i) => ringPosition(i, count));
    for (const { x, y } of places) assert.ok(Math.hypot(x, y) > 0.5 && Math.abs(x) <= 1.0001 && Math.abs(y) <= 1.0001);
    const keys = new Set(places.map(({ x, y }) => `${x.toFixed(2)} ${y.toFixed(2)}`));
    assert.equal(keys.size, count);
  }
});

test('a label sits in the middle of what is visible of its line', () => {
  const small = { w: 20, h: 20 };
  assert.equal(visibleMiddle(200, 0, small, small), 0.5);
  assert.equal(visibleMiddle(200, 0, { w: 100, h: 20 }, small), 0.6);
  const covered = visibleMiddle(10, 0, { w: 100, h: 20 }, { w: 100, h: 20 });
  assert.equal(covered, 0.5);
});

test('labels of parallel lines never overlap', () => {
  for (let angle = 0; angle < Math.PI; angle += 0.1) {
    const [dx, dy] = [Math.cos(angle), Math.sin(angle)];
    const spread = labelSpread(dx, dy, 90, 22);
    const apart = [Math.abs(2 * spread * dy), Math.abs(2 * spread * dx)];
    assert.ok(apart[0] >= 90 || apart[1] >= 22, `${angle}`);
    assert.ok(Number.isFinite(spread));
  }
});

const overlap = (a, b) => Math.min((a.w + b.w) / 2 - Math.abs(a.x - b.x), (a.h + b.h) / 2 - Math.abs(a.y - b.y));

test('nothing on the map covers anything else, however it is turned', () => {
  for (const [width, height] of [[532, 500], [320, 380], [532, 340], [1200, 800]]) {
    for (const count of [1, 2, 3, 4, 7, 12, 20]) {
      for (let turn = 0; turn < 6.3; turn += 0.7) {
        const bounds = { width, height };
        const want = () => [{ key: '', w: 80, h: 76, x: bounds.width / 2, y: bounds.height / 2 }, ...Array.from({ length: count }, (_, i) => {
          const place = turnPlace(ringPosition(i, count), turn);
          return { key: `d${i}`, w: 70 + (i % 4) * 25, h: 60 + (i % 3) * 16, x: bounds.width / 2 * (1 + place.x), y: bounds.height / 2 * (1 + place.y) };
        })];
        const labels = Array.from({ length: count * 2 }, (_, i) => ({ id: i, key: `d${i >> 1}`, w: i % 2 ? 62 : 98, h: 22, side: i % 2 ? 1 : -1 }));
        let spots = layoutMap(bounds, want(), labels, '');
        while (!spots && bounds.height < 4000) {
          bounds.height += 40;
          spots = layoutMap(bounds, want(), labels, '');
        }
        assert.ok(spots, `${count} devices in ${width}`);
        const boxes = [...spots.nodes.values(), ...spots.labels.values()];
        boxes.forEach((a, i) => {
          assert.ok(a.x - a.w / 2 >= 8 && a.x + a.w / 2 <= bounds.width - 8 && a.y - a.h / 2 >= 8 && a.y + a.h / 2 <= bounds.height - 8);
          // Two boxes drift up to 8px towards each other.
          for (const b of boxes.slice(i + 1)) assert.ok(overlap(a, b) <= -8 + 1e-6, `${count} devices in ${width}`);
        });
      }
    }
  }
});

test('a device that is moved onto another one pushes it away', () => {
  const box = (key) => ({ key, w: 90, h: 60, x: 200, y: 200 });
  const { nodes } = layoutMap({ width: 500, height: 500 }, [box('held'), box(''), box('other')], [], '');
  assert.deepEqual([nodes.get('held').x, nodes.get('held').y], [200, 200]);
  assert.ok(overlap(nodes.get('held'), nodes.get('')) < 0 && overlap(nodes.get(''), nodes.get('other')) < 0);
});

test('the label of a line between two other devices sits between them', () => {
  const box = (key, x, y) => ({ key, w: 60, h: 60, x, y });
  const nodes = [box('', 250, 400), box('a', 100, 100), box('b', 400, 100)];
  const { labels } = layoutMap({ width: 500, height: 500 }, nodes, [{ id: 'l', key: 'b', from: 'a', w: 40, h: 22, side: 0 }], '');
  assert.deepEqual([labels.get('l').x, labels.get('l').y], [250, 100]);
});

test('a line passes through its label', () => {
  const [a, b, p] = [{ x: 0, y: 0 }, { x: 100, y: 0 }, { x: 50, y: 30 }];
  assert.deepEqual(controlPoint(a, b, p), { x: 50, y: 60 });
});

test('two other devices have a line for each way, and the preferred one stands out', () => {
  const told = readPeerPaths({ paths: [
    { dns: 'b', tailscale: 4.2, lan: 0.6, direct: true, preferred: 'lan' },
    { dns: 'c', tailscale: 5, lan: 0.7, direct: false, preferred: 'lan' },
    { dns: 'd', lan: 'x', preferred: 'evil' }, { tailscale: 1 }, null,
  ] });
  assert.deepEqual([...told.keys()], ['b', 'c', 'd']);
  assert.deepEqual(linkPaths(told.get('b'), true), [
    { id: 'lan', ms: 0.6, used: true, dead: false }, { id: 'tailscale', ms: 4.2, used: false, dead: false },
  ]);
  // LAN is preferred there, but TailRemote does not answer on it.
  assert.deepEqual(linkPaths(told.get('c'), true).map((path) => path.used), [false, true]);
  assert.deepEqual(linkPaths(told.get('d'), true), [
    { id: 'lan', ms: null, used: false, dead: false }, { id: 'tailscale', ms: null, used: false, dead: true },
  ]);
  // An older version cannot tell, so nothing stands out.
  assert.deepEqual(linkPaths(undefined, true).map((path) => [path.id, path.ms, path.used]), [['lan', null, false], ['tailscale', null, false]]);
  assert.deepEqual(linkPaths(undefined, false).map((path) => path.id), ['lan']);
  assert.equal(readPeerPaths(null).size, 0);
});

test('the automatic path is the steadier one, then the faster one', () => {
  const run = (...pairs) => pairs.reduce((all, [lan, tailscale]) => addSample(all, { lan: { ms: lan }, tailscale: { ms: tailscale } }), []);
  assert.equal(autoPath(undefined), 'tailscale');
  assert.equal(autoPath(run([1, 20])), 'lan');
  // Tailscale goes through the same network then, and it encrypts.
  assert.equal(autoPath(run([1, 2])), 'tailscale');
  assert.equal(autoPath(run([95, 100])), 'tailscale');
  // Not back and forth around the limit.
  assert.equal(autoPath(run([1, 3.5]), 'lan'), 'lan');
  assert.equal(autoPath(run([1, 3.5]), 'tailscale'), 'tailscale');
  // One slow answer does not count.
  assert.equal(autoPath(run([1, 2], [1, 90], [1, 2])), 'tailscale');
  assert.equal(autoPath(run([1, 20], [null, 20], [1, 20])), 'tailscale');
  assert.equal(autoPath(run([5, 6], [5, null], [5, 6])), 'lan');
  assert.equal(autoPath(run([1, 20], [null, 20])), 'tailscale');
  assert.equal(autoPath(run([50, null])), 'lan');
  assert.equal(run(...Array(9).fill([1, 2])).length, 6);
  const lan = { ms: 1 };
  assert.equal(usedPath('auto', { lan }, 'lan'), 'lan');
  assert.equal(usedPath('auto', { lan: null }, 'lan'), 'tailscale');
  assert.equal(usedPath('auto', { lan }, undefined), 'tailscale');
});

test('a computer without Tailscale is listed once, with the shortest way to it', () => {
  const id = '0123456789abcdef';
  const row = { id, name: 'Studio', os: 'windows', lan: 1.2 };
  assert.deepEqual(readNearby({ nearby: [row, { ...row, id: '../x' }, { ...row, name: '' }, { ...row, lan: 'x' }, null] }), [{ id, name: 'Studio', ms: 1.2, url: '' }]);
  assert.equal(readNearby({ nearby: [{ ...row, url: 'http://192.168.1.4:7444' }] })[0].url, 'http://192.168.1.4:7444');
  assert.equal(readNearby({ nearby: [{ ...row, url: 'https://evil.example' }] })[0].url, '');
  assert.deepEqual(readNearby(undefined), []);
  const at = (key, ms) => ({ key, nearby: [{ id, name: 'Studio', ms }] });
  assert.equal(mergeNearby([at('b', 3), at('c', 1), at('d', 2)])[0].relay, 'c');
  // This computer needs no detour, however long the way is.
  assert.equal(mergeNearby([at('b', 1), at('', 9), at('c', 1)])[0].relay, '');
  assert.equal(mergeNearby([at('b', 1), { key: 'c' }]).length, 1);
  assert.deepEqual(
    withoutKnownDevices([{ id: 'lan', name: 'Studio' }, { id: 'other', name: 'Phone' }], [{ name: 'studio' }]),
    [{ id: 'other', name: 'Phone' }],
  );
});
