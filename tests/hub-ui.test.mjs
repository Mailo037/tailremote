import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import { LANGUAGES, PACKS, matchLanguage, setPlatform, t } from '../hub/ui/i18n.js';
import { hostTheme, isExpectedTailscaleError } from '../hub/ui/platform.js';
import { SUPPORTED_LOCALES } from '../web/i18n.js';

const read = (file) => fs.readFileSync(new URL(`../hub/ui/${file}`, import.meta.url), 'utf8');
const placeholders = (text) => (text.match(/\{\w+\}/g) || []).sort();

test('the Hub speaks every language of the web viewer', () => {
  assert.deepEqual(LANGUAGES.map(([code]) => code), SUPPORTED_LOCALES);
  assert.deepEqual(Object.keys(PACKS).sort(), [...SUPPORTED_LOCALES].sort());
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
  for (const [, id] of app.matchAll(/\$\('(\w+)'\)/g)) {
    assert.ok(html.includes(`id="${id}"`), `missing element #${id}`);
  }
});

test('app.js only calls commands the Hub provides', () => {
  const lib = fs.readFileSync(new URL('../hub/src-tauri/src/lib.rs', import.meta.url), 'utf8');
  const provided = lib.match(/generate_handler!\[([^\]]+)\]/)[1].split(',').map((name) => name.trim());
  const calls = [...read('app.js').matchAll(/(?:invoke\??\.?|offlineApi)\('(\w+)'/g)].map((m) => m[1]);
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
