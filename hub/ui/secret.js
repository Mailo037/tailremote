// Addresses and codes that are blurred until they are pressed, so that nobody reads them over the
// shoulder or in a screenshot. Another press blurs them again, and so does changing the page or hiding
// the window.
import { t } from './i18n.js';

/** Lists are rebuilt all the time, so what was pressed is remembered by its key. */
const shown = new Set();

/**
 * Blurs `el` until it is pressed, and again with the next press. Without a key it holds nothing secret
 * (any more). With `keepsClick`, a press on the visible text is left to the element itself.
 */
export function markSecret(el, key, { keepsClick = false } = {}) {
  const mode = !key ? '' : !shown.has(key) ? 'is-secret' : keepsClick ? 'is-kept' : 'is-shown';
  const isButton = el.tagName === 'BUTTON';
  if (key) el.dataset.secret = key;
  else delete el.dataset.secret;
  if (keepsClick) el.dataset.keepsClick = '';
  if ((el.dataset.secretMode || '') === mode) return;
  el.dataset.secretMode = mode;
  el.classList.toggle('is-secret', mode === 'is-secret');
  el.classList.toggle('is-shown', mode === 'is-shown');
  const pressable = mode === 'is-secret' || mode === 'is-shown';
  if (pressable) el.title = t(mode === 'is-secret' ? 'show' : 'hide');
  else el.removeAttribute('title');
  // The blurred text must not be read out. Some have a name of their own, like the QR codes.
  if (mode === 'is-secret' && !el.hasAttribute('aria-label')) {
    el.setAttribute('aria-label', t('show'));
    el.dataset.secretName = '';
  } else if (mode !== 'is-secret' && 'secretName' in el.dataset) {
    el.removeAttribute('aria-label');
    delete el.dataset.secretName;
  }
  if (isButton) return;
  if (pressable) {
    el.tabIndex = 0;
    el.setAttribute('role', 'button');
  } else {
    el.removeAttribute('tabindex');
    el.removeAttribute('role');
  }
}

/** A piece of text that is blurred until it is pressed. */
export function secretText(text, key = text) {
  const el = document.createElement('span');
  el.textContent = text;
  markSecret(el, key);
  return el;
}

function refresh() {
  for (const el of document.querySelectorAll('[data-secret]')) markSecret(el, el.dataset.secret, { keepsClick: 'keepsClick' in el.dataset });
}

export function hideSecret(key) {
  if (shown.delete(key)) refresh();
}

export function hideSecrets() {
  if (!shown.size) return;
  shown.clear();
  refresh();
}

export function installSecrets() {
  // Before the click of the element itself, which only gets it if it keeps its own.
  const toggle = (ev) => {
    const el = ev.target.closest?.('.is-secret, .is-shown');
    if (!el) return;
    ev.preventDefault();
    ev.stopPropagation();
    const { secret } = el.dataset;
    if (!shown.has(secret)) shown.add(secret);
    // The end of selecting the text to copy it is a click as well.
    else if (!getSelection().isCollapsed && getSelection().containsNode(el, true)) return;
    else shown.delete(secret);
    refresh();
  };
  document.addEventListener('click', toggle, true);
  document.addEventListener('keydown', (ev) => {
    // A button turns these keys into a click by itself.
    if ((ev.key === 'Enter' || ev.key === ' ') && ev.target.tagName !== 'BUTTON') toggle(ev);
  }, true);
  document.addEventListener('visibilitychange', () => {
    if (document.hidden) hideSecrets();
  });
}
