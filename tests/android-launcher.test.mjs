import test from 'node:test';
import assert from 'node:assert/strict';

Object.defineProperty(globalThis, 'navigator', { configurable: true, value: { language: 'en' } });
globalThis.document = {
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

const { HOST_ICON_KEYS, extractScannedHostUrl, isTailnetUrl, normalizeHostUrl, resolveHostIconKey } = await import('../android/assets/launcher.js');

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
