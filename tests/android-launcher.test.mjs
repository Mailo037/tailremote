import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';

Object.defineProperty(globalThis, 'navigator', { configurable: true, value: { language: 'en' } });
const node = () => ({ append: () => {}, setAttribute: () => {}, textContent: '' });
globalThis.document = {
  createElement: node,
  createElementNS: node,
  documentElement: { lang: 'en' },
  getElementById: () => ({
    onclick: null,
    onsubmit: null,
    addEventListener: () => {},
    replaceChildren: () => {},
    setAttribute: () => {},
    classList: { add: () => {}, remove: () => {}, toggle: () => {}, contains: () => false },
    style: {},
    hidden: false,
    textContent: '',
    value: '',
  }),
  querySelectorAll: () => [],
  addEventListener: () => {},
};
globalThis.window = {};
globalThis.location = { search: '' };
globalThis.localStorage = { getItem: () => null, setItem: () => {} };

const { DICT, HOST_ICON_KEYS, extractScannedHostUrl, networkMapLayout, normalizeHostUrl, pickLanguage, resolveHostIconKey } = await import('../android/assets/launcher.js');
const { canHavePrompts, promptAccess, promptNote, takePrompt } = await import('../android/assets/prompts.js');
const { gestureKind, pullDistance, PULL_TRIGGER, swipeStep } = await import('../android/assets/gestures.js');
const { formatBytes, hostStatus, isTooOld, tailscaleView, timeAgo, uptimeText, usage } = await import('../android/assets/info.js');
const { followRun, readLan, startRun, wakeRelays } = await import('../android/assets/power.js');
const { readSharedPhones, shareView } = await import('../android/assets/share.js');
const { isTailnetUrl, needsTailscale, tailscaleNotice } = await import('../android/assets/tailnet.js');
const { isNewerVersion, lanKey, updateRow, updateTarget } = await import('../android/assets/updates.js');

test('resolveHostIconKey respects explicit icon and falls back by platform', () => {
  assert.ok(HOST_ICON_KEYS.includes('gaming'));
  assert.equal(resolveHostIconKey({ icon: 'gaming', platform: 'windows' }), 'gaming');
  assert.equal(resolveHostIconKey({ platform: 'macos' }), 'laptop');
  assert.equal(resolveHostIconKey({ platform: 'linux' }), 'server');
  assert.equal(resolveHostIconKey({ platform: 'windows' }), 'desktop');
  assert.equal(resolveHostIconKey({}, 'darwin'), 'laptop');
});

test('normalizeHostUrl defaults Tailscale hostnames to https and port 7443', () => {
  assert.equal(normalizeHostUrl('my-pc.ts.net'), 'https://my-pc.ts.net:7443');
  assert.equal(normalizeHostUrl('my-pc.ts.net:8443'), 'https://my-pc.ts.net:8443');
  assert.equal(normalizeHostUrl('https://macbook.tail123.ts.net:7443/'), 'https://macbook.tail123.ts.net:7443');
});

test('normalizeHostUrl defaults local LAN IPv4 addresses to http and port 7443', () => {
  assert.equal(normalizeHostUrl('192.168.1.42'), 'http://192.168.1.42:7443');
  assert.equal(normalizeHostUrl('10.0.0.5:9000'), 'http://10.0.0.5:9000');
  assert.equal(normalizeHostUrl('https://192.168.1.42:7443'), 'https://192.168.1.42:7443');
});

test('isTailnetUrl separates Tailscale addresses from LAN addresses', () => {
  assert.equal(isTailnetUrl('https://my-pc.tail123.ts.net:7443'), true);
  assert.equal(isTailnetUrl('http://100.64.0.1:7443'), true);
  assert.equal(isTailnetUrl('http://100.127.255.1:7443'), true);
  assert.equal(isTailnetUrl('http://[fd7a:115c:a1e0::1]:7443'), true);
  assert.equal(isTailnetUrl('http://100.63.0.1:7443'), false);
  assert.equal(isTailnetUrl('http://100.128.0.1:7443'), false);
  assert.equal(isTailnetUrl('http://192.168.1.42:7443'), false);
  assert.equal(isTailnetUrl('garbage'), false);
});

test('without Tailscale on the phone a PC is not called offline', () => {
  const pc = { url: 'https://my-pc.tail123.ts.net:7443' };
  const lan = { url: 'http://192.168.1.42:7443' };
  const offline = { state: 'offline' };
  for (const state of ['off', 'missing']) {
    assert.equal(needsTailscale(pc, offline, { state }), true);
    assert.equal(needsTailscale(pc, undefined, { state }), true);
    assert.equal(needsTailscale(lan, offline, { state }), false);
    assert.equal(needsTailscale(pc, { state: 'online' }, { state }), false);
    // It answered before without Tailscale, so now it really is off.
    assert.equal(needsTailscale(pc, offline, { state }, true), false);
  }
  assert.equal(needsTailscale(pc, offline, { state: 'on' }), false);
  assert.equal(needsTailscale(pc, offline, { state: 'unknown' }), false);

  assert.deepEqual(hostStatus(offline, { needsTailscale: true }), { key: 'status.needsTailscale', tone: '' });
  assert.equal(hostStatus(offline, { needsTailscale: true, power: 'wake' }).key, 'power.running.wake');
  assert.deepEqual(promptAccess(pc, 'offline', '', true), { key: 'status.needsTailscale', usable: true });
  assert.equal(promptAccess(pc, 'ready', '', true).key, 'prompts.ready');
});

test('Devices says once whether the phone is connected to Tailscale', () => {
  assert.deepEqual(tailscaleNotice({ state: 'on' }, false, false), { card: false, line: true, chip: { key: 'ts.on', tone: 'on' } });
  assert.deepEqual(tailscaleNotice({ state: 'off' }, true, false), { card: true, line: false, chip: { key: 'ts.off', tone: 'off' } });
  // Nobody needs it, so off is no problem.
  assert.deepEqual(tailscaleNotice({ state: 'off' }, false, false), { card: false, line: true, chip: { key: 'ts.off', tone: '' } });
  assert.equal(tailscaleNotice({ state: 'missing' }, false, true).card, true);
  assert.equal(tailscaleNotice({ state: 'missing' }, false, false).line, false);
  assert.deepEqual(tailscaleNotice({ state: 'unknown' }, false, true), { card: false, line: false, chip: null });
});

test('normalizeHostUrl preserves paths and rejects empty or invalid input', () => {
  assert.equal(
    normalizeHostUrl('https://pc.ts.net:7443/display/1?token=abc'),
    'https://pc.ts.net:7443/display/1?token=abc',
  );
  assert.equal(normalizeHostUrl(''), null);
  assert.equal(normalizeHostUrl('   '), null);
});

test('extractScannedHostUrl handles direct URLs, tokens, deep links, and rejects garbage', () => {
  assert.equal(
    extractScannedHostUrl('https://gaming-pc.tail123.ts.net:7443'),
    'https://gaming-pc.tail123.ts.net:7443',
  );
  assert.equal(
    extractScannedHostUrl('http://192.168.1.50:7443/?t=secret123'),
    'http://192.168.1.50:7443/?t=secret123',
  );
  assert.equal(
    extractScannedHostUrl('tailremote://connect?url=https%3A%2F%2Fmy-pc.ts.net%3A7443'),
    'https://my-pc.ts.net:7443',
  );
  assert.equal(extractScannedHostUrl('192.168.0.10'), 'http://192.168.0.10:7443');
  assert.equal(extractScannedHostUrl('not a url at all'), null);
  assert.equal(extractScannedHostUrl('1234567890123'), null);
});

test('the app has every text in both languages', () => {
  assert.deepEqual(Object.keys(DICT.de).sort(), Object.keys(DICT.en).sort());
  const placeholders = (text) => (text.match(/\{\w+\}/g) || []).sort();
  for (const key of Object.keys(DICT.en)) assert.deepEqual(placeholders(DICT.de[key]), placeholders(DICT.en[key]), key);
  const html = readFileSync(new URL('../android/assets/launcher.html', import.meta.url), 'utf8');
  for (const [, key] of html.matchAll(/data-i18n(?:-label)?="([^"]+)"/g)) assert.ok(DICT.en[key], key);
});

test('the card for sharing the screen shows how to reach the phone', () => {
  assert.deepEqual(shareView({ active: false }), { sub: 'share.idle', facts: [], active: false });
  assert.equal(shareView(undefined).sub, 'share.idle');
  assert.equal(shareView({ active: false, failed: true }).sub, 'share.failed');
  // Without a network the code is of no use.
  assert.deepEqual(shareView({ active: true, code: 'A3K9M7', links: [] }), { sub: 'share.offline', facts: [], active: true });

  const links = [{ kind: 'lan', address: '192.168.0.20:7444' }, { kind: 'tailscale', address: '100.64.0.9:7444' }];
  const open = shareView({ active: true, code: 'A3K9M7', links, viewer: '' });
  assert.equal(open.sub, 'share.waiting');
  assert.deepEqual(open.facts, [
    { label: 'share.kind.lan', value: 'http://192.168.0.20:7444' },
    { label: 'share.kind.tailscale', value: 'http://100.64.0.9:7444' },
    { label: 'share.code', value: 'A3K9M7', code: true },
  ]);
  const watched = shareView({ active: true, code: 'A3K9M7', links, viewer: '192.168.0.30' });
  assert.deepEqual([watched.sub, watched.vars], ['share.watched', { name: '192.168.0.30' }]);

  // PCs that list this phone make the address and the code a detail.
  const told = shareView({ active: true, code: 'A3K9M7', links, told: ['Office', 'Studio'] });
  assert.deepEqual([told.sub, told.vars, told.told], ['share.told', { names: 'Office, Studio' }, true]);
  assert.equal(shareView({ active: true, code: 'A3K9M7', links: [], told: ['Office'] }).sub, 'share.offline');

  const states = [{ active: true, links, told: ['x'] }, {}, { failed: true }, { active: true }, { active: true, links }, { active: true, links, viewer: 'x' }];
  const kinds = ['lan', 'tailscale', 'vpn'].map((kind) => 'share.kind.' + kind);
  for (const key of [...states.map((state) => shareView(state).sub), 'share.code', ...kinds]) assert.ok(DICT.en[key], key);
});

test('the list shows each phone that shares its screen once', () => {
  const phone = { id: 'lan:A', name: 'Pixel', url: 'http://192.168.0.20:7444/t/A3K9M7' };
  assert.deepEqual(readSharedPhones([[phone], [], [{ ...phone, id: 'other' }]]), [phone]);
  for (const url of ['javascript:alert(1)', 'https://example.com/t/A3K9M7', 'http://1.2.3.4:7444/t/A3K9M7#x', undefined]) {
    assert.deepEqual(readSharedPhones([[{ ...phone, url }]]), [], url);
  }
});

test('approval prompts come from Windows PCs that can tell who asks', () => {
  assert.equal(canHavePrompts({}), true);
  assert.equal(canHavePrompts({ platform: 'windows' }), true);
  assert.equal(canHavePrompts({ platform: 'macos' }), false);

  const pc = { url: 'https://pc.tail123.ts.net:7443' };
  assert.deepEqual(promptAccess(pc, 'ready'), { key: 'prompts.ready', usable: true });
  assert.deepEqual(promptAccess(pc, 'refused', '2.7.3'), { key: 'prompts.refused', usable: false });
  // Hosts before 2.7.3 cannot offer the phone in their list yet.
  assert.deepEqual(promptAccess(pc, 'refused', '2.7.0'), { key: 'prompts.old', usable: false });
  assert.deepEqual(promptAccess(pc, 'unsupported'), { key: 'prompts.old', usable: false });
  assert.deepEqual(promptAccess(pc, 'offline'), { key: 'status.offline', usable: true });
  assert.equal(promptAccess({ url: 'http://192.168.1.42:7443' }, undefined).usable, false);
  assert.equal(promptAccess({ url: 'http://pc.tail123.ts.net:7443' }, 'ready').usable, false);

  // The QR code of a PC has the fingerprint of its key, so the local network is enough.
  const lan = { url: 'http://192.168.1.42:7444/T/A3K9M7.TGSYG3R9W3KRC87T5QPRKVV130VJAD2Z' };
  assert.deepEqual(promptAccess(lan, 'ready'), { key: 'prompts.ready', usable: true });
  assert.deepEqual(promptAccess(lan, 'passcode'), { key: 'lan.passcode', usable: false });
  assert.deepEqual(promptAccess({ url: 'http://192.168.1.42:7444/t/A3K9M7' }, undefined), { key: 'lan.scan', usable: false });
});

test('a prompt that stays open after a reply asks to try again', () => {
  const prompt = { id: '5', revision: '10', kind: 'credentials', image: '' };
  let entry = takePrompt(null, prompt);
  assert.equal(promptNote(entry), 'prompts.codeNote');
  entry = { ...entry, sending: true };
  assert.equal(promptNote(takePrompt(entry, prompt)), 'prompts.sending');
  const again = takePrompt(entry, { ...prompt, revision: '11' });
  assert.equal(again.sending, false);
  assert.equal(promptNote(again), 'prompts.retry');
  // Another prompt starts clean.
  assert.deepEqual(takePrompt(again, { ...prompt, id: '6' }).error, '');
  assert.equal(promptNote(takePrompt(null, { ...prompt, kind: 'unreachable' })), 'prompts.unreachable');
  assert.equal(promptNote(takePrompt(null, { ...prompt, kind: 'confirm' })), '');
});

test('device rows offer what is newer than the PC', () => {
  assert.equal(isNewerVersion('2.10.0', '2.9.9'), true);
  assert.equal(isNewerVersion('2.7.0', '2.7.0'), false);
  const online = { state: 'online', version: '2.7.0', updateState: 'idle' };
  assert.equal(updateTarget(online, '2.7.3'), '2.7.3');
  assert.equal(updateTarget({ ...online, updateAvailable: '2.8.0' }, '2.7.3'), '2.8.0');
  assert.equal(updateTarget({ ...online, state: 'offline' }, '2.7.3'), '');

  const row = updateRow({}, online, '2.7.3');
  assert.equal(row.canUpdate, true);
  assert.deepEqual(row.vars, { ver: '2.7.0', next: '2.7.3' });
  assert.equal(updateRow({}, online, '2.7.0').key, 'updates.current');
  // Without a finished check nobody knows whether this is the newest version.
  assert.equal(updateRow({}, online, '').key, 'updates.version');
  assert.equal(updateRow({}, { ...online, updateState: 'downloading', updateProgress: 0.42 }, '2.7.3').progress, 42);
  // The PC restarts during an update.
  assert.equal(updateRow({ version: '2.7.0' }, { state: 'offline' }, '2.7.3', true).key, 'update.restarting');
  assert.deepEqual(updateRow({ version: '2.7.0' }, { state: 'offline' }, '2.7.3').vars, { ver: '2.7.0' });
  const quiet = { state: 'online', version: '' };
  assert.equal(updateRow({ url: 'http://192.168.1.42:7444/t/A3K9M7' }, quiet, '2.7.3').key, 'lan.scan');
  const lan = { url: 'http://192.168.1.42:7444/T/A3K9M7.TGSYG3R9W3KRC87T5QPRKVV130VJAD2Z' };
  assert.equal(updateRow({ ...lan, version: '2.7.3' }, quiet, '2.7.3').key, 'lan.passcode');
  assert.equal(updateRow({ url: 'https://pc.tail123.ts.net:7443' }, quiet, '2.7.3').key, 'status.online');
});

test('the QR code of a PC keeps its key through scanning', () => {
  const key = 'TGSYG3R9W3KRC87T5QPRKVV130VJAD2Z';
  const url = extractScannedHostUrl(`HTTP://192.168.1.42:7444/T/A3K9M7.${key}`);
  assert.equal(url, `http://192.168.1.42:7444/T/A3K9M7.${key}`);
  assert.equal(lanKey(url), key);
  assert.equal(lanKey('http://192.168.1.42:7444/T/A3K9M7'), '');
  assert.equal(lanKey(`https://192.168.1.42:7444/T/A3K9M7.${key}`), '');
  assert.equal(lanKey('garbage'), '');
});

test('the app keeps only usable network cards of a PC', () => {
  const card = { mac: 'AA:BB:CC:DD:EE:01', ip: '192.168.1.5', broadcast: '192.168.1.255', subnet: '192.168.1.0/24' };
  const kept = { mac: card.mac, broadcast: card.broadcast, subnet: card.subnet };
  assert.deepEqual(readLan([card]), [kept]);
  assert.deepEqual(readLan(undefined), []);
  assert.deepEqual(readLan({ 0: card }), []);
  for (const bad of [null, { ...card, mac: 'AA-BB' }, { ...card, broadcast: '300.1.1.1' }, { ...card, broadcast: '1.1.1.1.' },
    { ...card, subnet: '192.168.1.0' }, { ...card, subnet: '192.168.1.0/32' }]) {
    assert.deepEqual(readLan([bad, card]), [kept], JSON.stringify(bad));
  }
});

test('only an online PC in the same network can wake another one', () => {
  const lan = (subnet) => [{ mac: 'AA:BB:CC:DD:EE:01', broadcast: '192.168.1.255', subnet }];
  const host = { url: 'https://a.ts.net:7443', lan: lan('192.168.1.0/24') };
  const near = { url: 'https://b.ts.net:7443', lan: lan('192.168.1.7/24') };
  const off = { url: 'https://c.ts.net:7443', lan: lan('192.168.1.0/24') };
  const far = { url: 'https://d.ts.net:7443', lan: lan('192.168.2.0/24') };
  const plain = { url: 'http://192.168.1.9:7443', lan: lan('192.168.1.0/24') };
  const unknown = { url: 'https://e.ts.net:7443' };
  const all = [host, near, off, far, plain, unknown];
  assert.deepEqual(wakeRelays(host, all, (h) => h !== off), [near]);
  assert.deepEqual(wakeRelays(unknown, all, () => true), []);
});

test('a power action ends when the PC is on or off as wanted', () => {
  const off = startRun('sleep', 0);
  assert.equal(followRun(off, false, 1), 'wait'); // the PC did not confirm yet
  off.sent = true;
  assert.equal(followRun(off, true, 2), 'wait');
  assert.equal(followRun(off, false, 3), 'wait');
  assert.equal(followRun(off, true, 4), 'wait');
  assert.equal(followRun(off, false, 5), 'wait');
  assert.equal(followRun(off, false, 6), 'done');
  const wake = { ...startRun('wake', 0), sent: true };
  assert.equal(followRun(wake, false, 1), 'wait');
  assert.equal(followRun(wake, false, 2), 'wait');
  assert.equal(followRun(wake, true, 3), 'done');
  assert.equal(followRun({ ...startRun('shutdown', 0), sent: true }, true, 10 * 60 * 1000), 'late');
});

test('the app speaks the chosen language, or the one of the phone', () => {
  assert.equal(pickLanguage('', 'de-AT'), 'de');
  assert.equal(pickLanguage('', 'fr-FR'), 'en');
  assert.equal(pickLanguage('en', 'de-DE'), 'en');
  assert.equal(pickLanguage('xx', 'de-DE'), 'de');
});

test('a PC that works or is busy is blue, one that is off is red', () => {
  assert.deepEqual(hostStatus({ state: 'online' }), { key: 'status.online', tone: 'on' });
  assert.equal(hostStatus({ state: 'checking' }).tone, 'busy');
  assert.equal(hostStatus({ state: 'offline' }).tone, 'off');
  assert.equal(hostStatus(undefined).tone, 'off');
  assert.deepEqual(hostStatus({ state: 'offline' }, { power: 'wake' }), { key: 'power.running.wake', tone: 'busy' });
  assert.equal(hostStatus({ state: 'offline' }, { updating: true }).tone, 'busy');
  for (const action of ['wake', 'sleep', 'shutdown']) assert.ok(DICT.en[hostStatus(null, { power: action }).key]);
});

test('the Info screen shows sizes, times and shares', () => {
  assert.equal(formatBytes(16 * 1024 ** 3, 'en'), '16 GB');
  assert.equal(formatBytes(9.75 * 1024 ** 3, 'de'), '9,8 GB');
  assert.equal(formatBytes(1.5 * 1024 ** 4, 'en'), '1.5 TB');
  assert.equal(formatBytes(400 * 1024 ** 2, 'en'), '400 MB');
  assert.deepEqual(uptimeText(90061), ['info.days', { d: 1, h: 1 }]);
  assert.deepEqual(uptimeText(3900), ['info.hours', { h: 1, m: 5 }]);
  assert.deepEqual(uptimeText(59), ['info.minutes', { m: 0 }]);
  const now = Date.UTC(2026, 0, 20);
  assert.equal(timeAgo(now - 5 * 60000, now, 'en'), '5 minutes ago');
  assert.equal(timeAgo(now - 86400000, now, 'de'), 'gestern');
  assert.match(timeAgo(now - 30 * 86400000, now, 'en'), /2025/);
  assert.deepEqual(usage({ total: 100, free: 25 }), { total: 100, free: 25, used: 75 });
  assert.equal(usage({ total: 0, free: 0 }), null);
  assert.equal(usage(undefined), null);
  assert.equal(isTooOld({ status: 404 }), true);
  assert.equal(isTooOld({ status: 400, code: 'invalid' }), true);
  assert.equal(isTooOld({ status: 403, code: 'access_denied' }), false);
});

test('Tailscale on a PC is enough, has an update, or is too old', () => {
  const pc = { state: 'on', version: '1.104.5', latest: '1.106.6', canUpdate: true };
  assert.deepEqual(tailscaleView(pc).text, { key: 'info.tsAvailable', vars: { ver: '1.104.5', next: '1.106.6' } });
  assert.equal(tailscaleView(pc).button, true);
  assert.equal(tailscaleView({ ...pc, latest: '1.104.5' }).text.key, 'info.tsCurrent');
  assert.equal(tailscaleView({ ...pc, latest: '1.104.5' }).button, false);
  // Without internet the PC does not know the newest version.
  assert.equal(tailscaleView({ ...pc, latest: '' }).text.key, 'info.tsEnough');
  const old = tailscaleView({ ...pc, version: '1.50.1', latest: '' });
  assert.deepEqual([old.text.key, old.text.vars.min, old.text.error, old.button], ['info.tsRequired', '1.52', true, true]);
  const byHand = tailscaleView({ ...pc, canUpdate: false });
  assert.deepEqual([byHand.button, byHand.note], [false, 'info.tsByHand']);
  assert.deepEqual([tailscaleView(pc, true).button, tailscaleView(pc, true).chip.tone], [false, 'busy']);
  assert.deepEqual(tailscaleView({ state: 'missing' }), { chip: { key: 'ts.missing', tone: 'off' }, text: null, button: false, note: '' });
});

test('a finger swipes, pulls or scrolls', () => {
  assert.equal(gestureKind(-12, 5, true), 'swipe');
  assert.equal(gestureKind(3, 12, true), 'pull');
  assert.equal(gestureKind(3, 12, false), '');
  assert.equal(gestureKind(3, -12, true), '');
  assert.equal(swipeStep(-200, 400, 0), 1);
  assert.equal(swipeStep(200, 400, 0), -1);
  assert.equal(swipeStep(-40, 400, 0), 0);
  assert.equal(swipeStep(-40, 400, -1), 1);
  // Thrown back towards the start.
  assert.equal(swipeStep(-40, 400, 1), 0);
  assert.equal(gestureKind(40, 5, true, true), '', 'a swipe on a device row belongs to the row');
  assert.equal(gestureKind(5, 40, true, true), 'pull');
  assert.equal(pullDistance(-10), 0);
  assert.ok(pullDistance(60) < PULL_TRIGGER && pullDistance(200) > PULL_TRIGGER);
});

test('the boxes of the network map never touch each other', () => {
  const [width, boxWidth, boxHeight] = [264, 84, 62]; // the map on a phone that is 320px wide
  for (let count = 1; count <= 6; count++) {
    const { rows, phone, devices } = networkMapLayout(count);
    assert.equal(devices.length, count);
    const boxes = [phone, ...devices].map(([x, y]) => [(x * width) / 100, (y * rows * 88) / 100]);
    boxes.forEach(([x, y], i) => {
      assert.ok(x >= boxWidth / 2 && x <= width - boxWidth / 2, `${count} devices: box ${i} is cut off`);
      for (const [ox, oy] of boxes.slice(i + 1)) {
        assert.ok(Math.abs(x - ox) >= boxWidth || Math.abs(y - oy) >= boxHeight, `${count} devices: box ${i} overlaps`);
      }
    });
  }
});
