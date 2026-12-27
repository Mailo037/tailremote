import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import { FLAG_CODES } from '../hub/ui/flags.js';
import { LANGUAGES, PACKS, matchLanguage, setPlatform, t } from '../hub/ui/i18n.js';
import { hostTheme, isExpectedTailscaleError } from '../hub/ui/platform.js';
import {
  isNewerVersion,
  isUpdateRunning,
  peerUpdateTarget,
  readPeerStatus,
  versionLabel,
} from '../hub/ui/versions.js';
import { SUPPORTED_LOCALES } from '../web/i18n.js';

const read = (file) => fs.readFileSync(new URL(`../hub/ui/${file}`, import.meta.url), 'utf8');
const placeholders = (text) => (text.match(/\{\w+\}/g) || []).sort();

test('the Hub speaks every language of the web viewer', () => {
  assert.deepEqual(LANGUAGES.map(([code]) => code), SUPPORTED_LOCALES);
  assert.deepEqual(Object.keys(PACKS).sort(), [...SUPPORTED_LOCALES].sort());
});

test('every language has a flag', () => {
  assert.deepEqual([...FLAG_CODES].sort(), LANGUAGES.map(([code]) => code).sort());
});

test('Hub language packs have the same keys and placeholders as English', () => {
  const keys = Object.keys(PACKS.en);
  for (const [lang, pack] of Object.entries(PACKS)) {
    assert.deepEqual(Object.keys(pack).sort(), [...keys].sort(), lang);
    for (const key of keys) {
      assert.ok(pack[key].trim(), `${lang}.${key} is empty`);
      assert.deepEqual(placeholders(pack[key]), placeholders(PACKS.en[key]), `${lang}.${key}`);
    }
  }
});

test('app.js only uses strings and elements that exist', () => {
  const app = read('app.js');
  const html = read('index.html');
  for (const [, key] of app.matchAll(/\bt\('(\w+)'/g)) {
    assert.ok(Object.hasOwn(PACKS.en, key), `missing string ${key}`);
  }
  for (const [, key] of read('alert.js').matchAll(/\bt\('(\w+)'/g)) {
    assert.ok(Object.hasOwn(PACKS.en, key), `missing string ${key}`);
  }
  for (const [, id] of app.matchAll(/\$\('(\w+)'\)/g)) {
    assert.ok(html.includes(`id="${id}"`), `missing element #${id}`);
  }
});

test('app.js only calls commands the Hub provides', () => {
  const lib = fs.readFileSync(new URL('../hub/src-tauri/src/lib.rs', import.meta.url), 'utf8');
  const provided = lib.match(/generate_handler!\[([^\]]+)\]/)[1].split(',').map((name) => name.trim().split('::').at(-1));
  const calls = [...(read('app.js') + read('alert.js')).matchAll(/(?:invoke\??\.?|offlineApi)\('(\w+)'/g)].map((m) => m[1]);
  assert.ok(calls.includes('offline_peers') && calls.includes('host_request'));
  for (const name of calls) assert.ok(provided.includes(name), `missing command ${name}`);
});

test('system language tags map to a pack', () => {
  assert.equal(matchLanguage('de-AT'), 'de');
  assert.equal(matchLanguage('pt-BR'), 'pt');
  assert.equal(matchLanguage('zh-CN'), 'zh-Hans');
  assert.equal(matchLanguage('zh-TW'), 'zh-Hant');
  assert.equal(matchLanguage('zh-Hant-HK'), 'zh-Hant');
  assert.equal(matchLanguage('nl-NL'), 'en');
  assert.equal(matchLanguage(undefined), 'en');
});

test('macOS calls this computer a Mac, without touching device names', () => {
  setPlatform('macos');
  assert.doesNotMatch(t('shareTitle'), /PC/);
  assert.match(t('shareTitle'), /Mac/);
  assert.match(t('onboardHostOk', { name: 'Office PC' }), /Office PC/);
  setPlatform('windows');
  assert.match(t('shareTitle'), /PC/);
});

test('expected Tailscale states are not treated as failures', () => {
  assert.ok(isExpectedTailscaleError('Connect to Tailscale'));
  assert.ok(isExpectedTailscaleError('Connect to Tailscale.'));
  assert.ok(isExpectedTailscaleError('Tailscale is reconnecting...'));
  assert.ok(!isExpectedTailscaleError('Tailscale userspace networking (TUN=false) is not supported.'));
});

test('host theme colours are validated before they reach the page', () => {
  const theme = hostTheme({ bg: '#1a1b26', fg: '#a9b1d6', accent: '#7aa2f7', surface: 'red;' });
  assert.equal(theme['--bg'], '#1a1b26');
  assert.equal(theme['--accent-ink'], '#101113');
  assert.match(theme['--s1'], /^color-mix/);
  assert.ok(Object.values(hostTheme(undefined)).every((v) => v === null));
  assert.equal(hostTheme({ bg: 'url(x)', fg: '#ffffff' })['--bg'], null);
});

test('the sidebar has a button and a page for each entry', () => {
  const html = read('index.html');
  const list = read('app.js').match(/const PAGES = \[([\s\S]*?)\n\];/)[1];
  const pages = [...list.matchAll(/\['(\w+)', '\w+', '(\w+)'\]/g)];
  assert.deepEqual(pages.map((m) => m[1]), ['share', 'devices', 'access', 'alerts', 'settings']);
  assert.ok(!html.includes('updatesNavBtn'));
  assert.ok(!html.includes('updatesPage'));
  for (const [, page, label] of pages) {
    assert.ok(html.includes(`id="${page}NavBtn"`) && html.includes(`id="${page}Page"`), page);
    assert.ok(Object.hasOwn(PACKS.en, label), label);
  }
});

test('versions are compared by number', () => {
  assert.ok(isNewerVersion('2.10.0', 'v2.9.9'));
  assert.ok(!isNewerVersion('2.6.6', '2.6.6'));
  assert.ok(!isNewerVersion('2.6.5', '2.6.6'));
  assert.ok(!isNewerVersion('latest', '2.6.6'));
  assert.equal(versionLabel('2.6.6'), 'v2.6.6');
  assert.equal(versionLabel('v2.7.0-beta'), 'v2.7.0-beta');
  assert.equal(versionLabel('<b>'), '');
});

test('a device can update when it or this computer knows a newer version', () => {
  const info = readPeerStatus({ update: { current: '2.6.4', state: 'idle' } });
  assert.equal(info.version, '2.6.4');
  assert.equal(peerUpdateTarget(info, '2.6.6'), '2.6.6');
  assert.equal(peerUpdateTarget(info, '2.6.4'), '');
  assert.equal(peerUpdateTarget({ ...info, available: '2.7.0' }, '2.6.6'), '2.7.0');
  assert.equal(peerUpdateTarget(undefined, '2.6.6'), '');
  assert.equal(peerUpdateTarget(readPeerStatus(null), '2.6.6'), '');
});

test('another host cannot send odd values into the Hub', () => {
  const info = readPeerStatus({ update: { current: '<img>', state: 5, progress: 'x', error: {} } });
  assert.deepEqual(info, { version: '', available: '', phase: 'idle', progress: 0, error: '', power: [] });
  assert.deepEqual(readPeerStatus({ power: 'sleep' }).power, []);
  assert.deepEqual(readPeerStatus({ power: ['format', 'shutdown', 'sleep'] }).power, ['sleep', 'shutdown']);
  assert.ok(isUpdateRunning('downloading') && !isUpdateRunning('available'));
});

test('the boxes of the network map never touch each other', async () => {
  const { networkMapLayout } = await import('../hub/ui/map-layout.js');
  const [boxWidth, boxHeight, rowHeight] = [30, 62, 88]; // widths in percent, heights in pixels
  for (let count = 1; count <= 6; count++) {
    const { rows, self, devices } = networkMapLayout(count);
    assert.equal(devices.length, count);
    const boxes = [self, ...devices].map(([x, y]) => [x, (y * rows * rowHeight) / 100]);
    boxes.forEach(([x, y], i) => {
      assert.ok(x >= boxWidth / 2 && x <= 100 - boxWidth / 2, `${count} devices: box ${i} is cut off`);
      for (const [ox, oy] of boxes.slice(i + 1)) {
        assert.ok(Math.abs(x - ox) >= boxWidth || Math.abs(y - oy) >= boxHeight, `${count} devices: box ${i} overlaps`);
      }
    });
  }
});
