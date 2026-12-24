import de from './i18n/de.js';
import en from './i18n/en.js';
import es from './i18n/es.js';
import fr from './i18n/fr.js';
import ja from './i18n/ja.js';
import ko from './i18n/ko.js';
import pt from './i18n/pt.js';
import zhHans from './i18n/zh-Hans.js';
import zhHant from './i18n/zh-Hant.js';

export const PACKS = { en, 'zh-Hans': zhHans, 'zh-Hant': zhHant, ja, ko, de, fr, es, pt };

export const LANGUAGES = [
  ['en', 'English'],
  ['zh-Hans', '简体中文'],
  ['zh-Hant', '繁體中文'],
  ['ja', '日本語'],
  ['ko', '한국어'],
  ['de', 'Deutsch'],
  ['fr', 'Français'],
  ['es', 'Español'],
  ['pt', 'Português'],
];

const STORAGE_LANG = 'tailremote.hub.lang';

let platform = '';

/** Best pack for a BCP 47 tag such as `de-AT` or `zh-TW`. */
export function matchLanguage(tag) {
  const lower = String(tag || '').toLowerCase();
  if (/^zh\b/.test(lower)) return /\b(hant|tw|hk|mo)\b/.test(lower) ? 'zh-Hant' : 'zh-Hans';
  const base = lower.split('-')[0];
  return Object.hasOwn(PACKS, base) ? base : 'en';
}

function loadChoice() {
  try {
    const saved = localStorage.getItem(STORAGE_LANG);
    if (saved && Object.hasOwn(PACKS, saved)) return saved;
  } catch {}
  return 'system';
}

let choice = loadChoice();

/** The user's pick: a language code, or `system`. */
export function getLangChoice() {
  return choice;
}

export function getLang() {
  return choice === 'system' ? matchLanguage(globalThis.navigator?.language) : choice;
}

export function setLang(code) {
  if (code !== 'system' && !Object.hasOwn(PACKS, code)) return;
  choice = code;
  try {
    if (code === 'system') localStorage.removeItem(STORAGE_LANG);
    else localStorage.setItem(STORAGE_LANG, code);
  } catch {}
  document.documentElement.lang = getLang();
}

export function setPlatform(name) {
  platform = name;
}

export function t(key, vars) {
  let str = PACKS[getLang()][key] ?? en[key] ?? key;
  // The packs always say "PC" for the computer the Hub runs on.
  if (platform === 'macos') str = str.replace(/\bPC\b/g, 'Mac');
  if (vars) {
    for (const [k, v] of Object.entries(vars)) {
      str = str.replaceAll(`{${k}}`, String(v));
    }
  }
  return str;
}
