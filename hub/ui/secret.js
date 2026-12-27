// Addresses and codes that are blurred until they are pressed, so that nobody reads them over the
// shoulder or in a screenshot. They are blurred again after the page changes or the window is hidden.
import { t } from './i18n.js';

/** Lists are rebuilt all the time, so what was pressed is remembered by its key. */
const shown = new Set();

/** Blurs `el` until it is pressed. Without a key it holds nothing secret (any more). */
export function markSecret(el, key) {
  const secret = Boolean(key) && !shown.has(key);
  const isButton = el.tagName === 'BUTTON';
  if (key) el.dataset.secret = key;
  else delete el.dataset.secret;
  if (el.classList.contains('is-secret') === secret) return;
  el.classList.toggle('is-secret', secret);
  if (secret) {
    el.title = t('show');
    // Some have a name of their own, like the QR codes.
    if (!el.hasAttribute('aria-label')) {
      el.setAttribute('aria-label', t('show'));
      el.dataset.secretName = '';
    }
    if (!isButton) {
      el.tabIndex = 0;
      el.setAttribute('role', 'button');
    }
    return;
  }
  el.removeAttribute('title');
  if ('secretName' in el.dataset) el.removeAttribute('aria-label');
  delete el.dataset.secretName;
  if (isButton) return;
  el.removeAttribute('tabindex');
  el.removeAttribute('role');
}

/** A piece of text that is blurred until it is pressed. */
export function secretText(text, key = text) {
  const el = document.createElement('span');
  el.textContent = text;
  markSecret(el, key);
  return el;
}

function refresh() {
  for (const el of document.querySelectorAll('[data-secret]')) markSecret(el, el.dataset.secret);
}

export function hideSecrets() {
  if (!shown.size) return;
  shown.clear();
  refresh();
}

export function installSecrets() {
  // Before the click of the element itself: the first press only shows what is there.
  const reveal = (ev) => {
    const el = ev.target.closest?.('.is-secret');
    if (!el) return;
    ev.preventDefault();
    ev.stopPropagation();
    shown.add(el.dataset.secret);
    refresh();
  };
  document.addEventListener('click', reveal, true);
  document.addEventListener('keydown', (ev) => {
    // A button turns these keys into a click by itself.
    if ((ev.key === 'Enter' || ev.key === ' ') && ev.target.tagName !== 'BUTTON') reveal(ev);
  }, true);
  document.addEventListener('visibilitychange', () => {
    if (document.hidden) hideSecrets();
  });
}
