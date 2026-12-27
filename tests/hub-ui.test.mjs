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
import { phoneAskStep } from '../hub/ui/phone-ask.js';
import { heldOffset } from '../hub/ui/row-drag.js';
import { tooltipPlace } from '../hub/ui/tooltip.js';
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

test('a phone that is asked for its screen opens once the user agreed there', () => {
  const url = 'http://192.168.0.20:7444/t/A3K9M7';
  assert.deepEqual(phoneAskStep({ state: 'sharing', url }, 0), { url });
  assert.deepEqual(phoneAskStep({ state: 'waiting' }, 1000), { text: 'phoneAsking' });
  assert.deepEqual(phoneAskStep({ state: 'waiting' }, 9000), { text: 'phoneAskOpen' });
  assert.deepEqual(phoneAskStep({ state: 'seen' }, 9000), { text: 'phoneAskConfirm' });
  assert.deepEqual(phoneAskStep(null, 1000), { text: 'phoneAsking' });
  const ends = [{ state: 'declined' }, { state: 'gone' }, { state: 'sharing' }].map((answer) => phoneAskStep(answer, 0).failed);
  assert.deepEqual(ends, ['phoneAskDeclined', 'phoneAskFailed', 'phoneAskFailed']);
  for (const key of ['phoneAsking', 'phoneAskOpen', 'phoneAskConfirm', ...ends]) assert.ok(PACKS.en[key], key);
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

test('the Hub and the viewer have the same tooltips', () => {
  const lines = (text) => text.replaceAll('\r\n', '\n');
  assert.equal(lines(read('tooltip.js')), lines(fs.readFileSync(new URL('../web/tooltip.js', import.meta.url), 'utf8')));
});

test('a tooltip stays inside the window', () => {
  const view = { width: 400, height: 300 };
  const tip = { width: 100, height: 24 };
  const box = (left, top) => ({ left, top, right: left + 30, bottom: top + 30 });
  assert.deepEqual(tooltipPlace(box(100, 100), tip, view), { x: 65, y: 138 });
  assert.deepEqual(tooltipPlace(box(0, 100), tip, view), { x: 8, y: 138 });
  assert.deepEqual(tooltipPlace(box(370, 265), tip, view), { x: 292, y: 233 });
  assert.deepEqual(tooltipPlace(box(10, 100), tip, view, true), { x: 48, y: 103 });
  assert.deepEqual(tooltipPlace(box(300, 100), tip, view, true), { x: 265, y: 138 });
});

test('a dragged row stays between its place and the other one', () => {
  assert.deepEqual([-100, -30, 20].map((moved) => heldOffset(moved, -50) + 0), [-50, -30, 0]);
  assert.deepEqual([100, 30, -20].map((moved) => heldOffset(moved, 50) + 0), [50, 30, 0]);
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
