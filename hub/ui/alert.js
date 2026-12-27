import { createIcon } from './icons.js';
import { getLang, setPlatform, t } from './i18n.js';
import { installTooltips } from './tooltip.js';

// The small window for approval prompts of other PCs. The field sits right below the prompt, so
// answering needs no session.

const invoke = window.__TAURI__.core.invoke;
const list = document.getElementById('alertList');
const entries = new Map();

/** The name the user gave this device in the Hub. */
function deviceName(alert) {
  try {
    const own = JSON.parse(localStorage.getItem('tailremote.hub.deviceOverrides') || '{}');
    return own[alert.dns || alert.peer]?.name?.trim() || alert.name;
  } catch {
    return alert.name;
  }
}

function element(tag, className, text = '') {
  const el = document.createElement(tag);
  el.className = className;
  el.textContent = text;
  return el;
}

function button(className, label) {
  const btn = element('button', `btn ${className}`, label);
  btn.type = 'button';
  return btn;
}

function createEntry() {
  const form = element('form', 'alert-entry');
  const head = element('div', 'alert-head');
  const title = element('h1', 'alert-title');
  const close = button('btn-icon', '');
  close.title = t('close');
  close.appendChild(createIcon('close'));
  head.append(title, close);

  const image = element('img', 'alert-image');
  image.alt = '';
  image.addEventListener('load', fit);
  const code = element('input', 'input');
  code.type = 'password';
  code.autocomplete = 'off';
  code.maxLength = 128;
  code.placeholder = t('alertCode');
  code.setAttribute('aria-label', t('alertCode'));
  const note = element('p', 'alert-note');
  note.setAttribute('role', 'status');
  const actions = element('div', 'alert-actions');
  const deny = button('btn-neutral', t('alertDeny'));
  const allow = button('btn-accent', t('alertAllow'));
  deny.prepend(createIcon('close'));
  allow.prepend(createIcon('check'));
  allow.type = 'submit';
  actions.append(deny, allow);
  form.append(head, image, code, note, actions);

  const entry = { form, title, image, code, note, actions, deny, allow, alert: null, sending: false, error: '' };
  form.addEventListener('submit', (ev) => {
    ev.preventDefault();
    answer(entry, true);
  });
  deny.addEventListener('click', () => answer(entry, false));
  close.addEventListener('click', () => {
    code.value = '';
    invoke('alerts_dismiss', { peer: entry.alert.peer, id: entry.alert.id });
  });
  return entry;
}

async function answer(entry, allow) {
  const { alert, code } = entry;
  if (entry.sending || (allow && alert.prompt === 'credentials' && !code.value)) return;
  entry.sending = true;
  entry.error = '';
  const typed = allow && alert.prompt === 'credentials' ? code.value : '';
  code.value = '';
  renderEntry(entry);
  const res = await invoke('alerts_answer', { peer: alert.peer, id: alert.id, allow, code: typed });
  // After a reply that arrived, the other PC reports the closed or the still open prompt.
  if (res.ok) return;
  entry.sending = false;
  entry.error = t('alertFailed', { name: deviceName(alert) });
  renderEntry(entry);
}

function renderEntry(entry) {
  const { alert } = entry;
  const name = deviceName(alert);
  const reachable = alert.prompt !== 'unreachable';
  const wantsCode = alert.prompt === 'credentials';
  entry.title.textContent = t('alertTitle', { name });
  entry.image.hidden = !alert.image;
  const src = alert.image ? `data:image/jpeg;base64,${alert.image}` : '';
  if (src && entry.image.src !== src) entry.image.src = src;
  entry.code.hidden = !wantsCode;
  entry.code.disabled = entry.sending;
  entry.actions.hidden = !reachable;
  entry.deny.disabled = entry.sending;
  entry.allow.disabled = entry.sending || (wantsCode && !entry.code.value);

  let note = '';
  if (!reachable) note = t('alertUnreachable', { name });
  else if (entry.sending) note = t('alertSending', { name });
  else if (entry.error) note = entry.error;
  else if (alert.test) note = t('alertsTestNote');
  else if (wantsCode) note = t('alertCodeNote', { name });
  entry.note.textContent = note;
  entry.note.hidden = !note;
  entry.note.classList.toggle('is-error', Boolean(entry.error) && !entry.sending);
  fit();
}

function fit() {
  invoke('alerts_fit', { height: list.offsetHeight });
}

async function refresh() {
  const alerts = await invoke('alerts_list');
  const open = new Set(alerts.map((a) => a.peer));
  for (const [peer, entry] of entries) {
    if (open.has(peer)) continue;
    entry.form.remove();
    entries.delete(peer);
  }
  for (const alert of alerts) {
    let entry = entries.get(alert.peer);
    if (!entry) {
      entry = createEntry();
      entries.set(alert.peer, entry);
      list.appendChild(entry.form);
      entry.code.addEventListener('input', () => renderEntry(entry));
    }
    const before = entry.alert;
    entry.alert = alert;
    if (before && before.id !== alert.id) {
      entry.sending = false;
      entry.error = '';
      entry.code.value = '';
    } else if (before && before.revision !== alert.revision && entry.sending) {
      // The same prompt is still open after the reply.
      entry.sending = false;
      entry.error = t('alertRetry');
    }
    renderEntry(entry);
  }
}

// The window opens without the focus. Once the user clicks into it, the field is ready.
window.addEventListener('focus', () => {
  const entry = [...entries.values()].find((e) => !e.code.hidden && !e.code.disabled);
  if (entry && !list.contains(document.activeElement)) entry.code.focus();
});
document.addEventListener('contextmenu', (ev) => ev.preventDefault());
installTooltips();

setPlatform((await invoke('get_env_info')).platform);
document.documentElement.lang = getLang();
await window.__TAURI__.event.listen('alerts-changed', refresh);
refresh();
