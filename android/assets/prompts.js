import { isNewerVersion, lanKey } from './updates.js';

// The Requests screen: approval prompts (UAC) of the user's Windows PCs, answered without a session.
// MainActivity follows the prompts and calls the functions below with what it finds.

// Older hosts cannot be told to accept a phone.
const FIRST_VERSION_WITH_PHONES = '2.7.3';
const ANSWER_TIMEOUT_MS = 20000;

// What works or is under way is blue, a PC that is off is red.
const ROW_TONES = { 'prompts.ready': 'isAccent', 'status.checking': 'isAccent', 'status.offline': 'isError' };

/** Only Windows has these prompts. An unknown platform may still turn out to be one. */
export function canHavePrompts(host) {
  return !host?.platform || String(host.platform).toLowerCase() === 'windows';
}

/** Tailscale proves to the host who is asking. */
export function reachedThroughTailscale(url) {
  try {
    const u = new URL(url);
    return u.protocol === 'https:' && u.hostname.toLowerCase().endsWith('.ts.net');
  } catch {
    return false;
  }
}

/** What the row of a PC says: `{ key, usable }` with a key of the dictionary. */
export function promptAccess(host, state, version = '', needsTailscale = false) {
  if (!reachedThroughTailscale(host.url) && !lanKey(host.url)) return { key: 'lan.scan', usable: false };
  if (state === 'ready') return { key: 'prompts.ready', usable: true };
  const old = version && isNewerVersion(FIRST_VERSION_WITH_PHONES, version);
  if (state === 'unsupported' || (state === 'refused' && old)) return { key: 'prompts.old', usable: false };
  if (state === 'passcode') return { key: 'lan.passcode', usable: false };
  if (state === 'refused') return { key: 'prompts.refused', usable: false };
  if (needsTailscale) return { key: 'status.needsTailscale', usable: true };
  return { key: state === 'offline' ? 'status.offline' : 'status.checking', usable: true };
}

/** The next state of a card after the PC reported its prompt. */
export function takePrompt(entry, prompt) {
  if (!entry || entry.prompt.id !== prompt.id) return { prompt, sending: false, error: '' };
  // The same prompt with a new picture after a reply: Windows did not accept it.
  if (entry.sending && entry.prompt.revision !== prompt.revision) return { prompt, sending: false, error: 'prompts.retry' };
  return { ...entry, prompt };
}

/** The line below the field. */
export function promptNote({ prompt, sending, error }) {
  if (prompt.kind === 'unreachable') return 'prompts.unreachable';
  if (sending) return 'prompts.sending';
  if (error) return error;
  return prompt.kind === 'credentials' ? 'prompts.codeNote' : '';
}

export function createPromptsScreen({ t, $, native, getHosts, waitsForTailscale, hostLabel, hostVersion, createHostIcon, createIcon, saveData, runsInBackground, onCount }) {
  const cards = new Map(); // host id -> { entry, view }
  let states = new Map();
  let setup = { notifications: true, battery: true };

  function element(tag, className, text = '') {
    const el = document.createElement(tag);
    if (className) el.className = className;
    if (text) el.textContent = text;
    return el;
  }

  function button(className) {
    const btn = element('button', `btn ${className}`);
    btn.type = 'button';
    return btn;
  }

  function createCard(hostId) {
    const form = element('form', 'card promptCard');
    form.noValidate = true;
    // Closed at first, so that several prompts stay easy to survey.
    const title = element('span', 'rowTitle');
    const kind = element('span', 'rowSub');
    const info = element('span', 'rowInfo');
    info.append(title, kind);
    const icon = element('span', 'iconTile');
    const head = element('button', 'promptHead');
    head.type = 'button';
    head.append(icon, info);
    // The same as the title, only for the finger. Screen readers have the title.
    const arrow = element('button', 'promptArrow');
    arrow.type = 'button';
    arrow.tabIndex = -1;
    arrow.setAttribute('aria-hidden', 'true');
    arrow.append(createIcon('chevronDown'));
    head.onclick = arrow.onclick = () => setOpen(card, head.getAttribute('aria-expanded') !== 'true');
    // Answers without opening the card.
    const quick = element('div', 'promptQuick');
    const quickDeny = button('btnIcon btnNeutral', '');
    const quickAllow = button('btnIcon btnAccent', '');
    quickDeny.append(createIcon('close'));
    quickAllow.append(createIcon('check'));
    quick.append(quickDeny, quickAllow);
    const top = element('div', 'promptTop');
    top.append(head, quick, arrow);
    const image = element('img', 'promptImage');
    image.alt = '';
    const code = element('input', 'textInput');
    code.type = 'password';
    code.autocomplete = 'off';
    code.maxLength = 128;
    code.enterKeyHint = 'send';
    const note = element('p', 'promptNote');
    note.setAttribute('role', 'status');
    const actions = element('div', 'sheetActions');
    const deny = button('btnNeutral');
    const allow = button('btnAccent');
    allow.type = 'submit';
    actions.append(deny, allow);
    const body = element('div', 'promptBody');
    const content = element('div', 'promptContent');
    content.append(image, code, note, actions);
    body.append(content);
    form.append(top, body);

    const card = { entry: null, timer: 0, form, head, body, icon, title, kind, quick, quickDeny, quickAllow, image, code, note, actions, deny, allow };
    form.onsubmit = (e) => {
      e.preventDefault();
      answer(hostId, true);
    };
    deny.onclick = quickDeny.onclick = () => answer(hostId, false);
    quickAllow.onclick = () => {
      if (card.entry.prompt.kind !== 'credentials') return answer(hostId, true);
      setOpen(card, true);
      code.focus();
    };
    code.oninput = () => renderCard(hostId);
    setOpen(card, false);
    return card;
  }

  function setOpen(card, open) {
    card.head.setAttribute('aria-expanded', String(open));
    card.form.classList.toggle('isOpen', open);
    card.body.inert = !open;
    card.quick.inert = open;
  }

  function answer(hostId, allow) {
    const card = cards.get(hostId);
    if (!card || card.entry.sending) return;
    const { prompt } = card.entry;
    const wantsCode = allow && prompt.kind === 'credentials';
    if (wantsCode && !card.code.value) return;
    const typed = wantsCode ? card.code.value : '';
    card.code.value = '';
    card.code.blur();
    card.entry = { prompt, sending: true, error: '' };
    renderCard(hostId);
    clearTimeout(card.timer);
    card.timer = setTimeout(() => failed(hostId, prompt.id), ANSWER_TIMEOUT_MS);
    native?.answerPrompt?.(hostId, prompt.id, allow, typed);
  }

  function failed(hostId, promptId) {
    const card = cards.get(hostId);
    if (!card?.entry.sending || card.entry.prompt.id !== promptId) return;
    card.entry = { ...card.entry, sending: false, error: 'prompts.failed' };
    setOpen(card, true); // the reason stands inside
    renderCard(hostId);
  }

  function renderCard(hostId) {
    const card = cards.get(hostId);
    const host = getHosts().find((h) => h.id === hostId);
    if (!card || !host) return;
    const { entry } = card;
    const { prompt, sending, error } = entry;
    const name = hostLabel(host);
    const wantsCode = prompt.kind === 'credentials';
    card.title.textContent = name;
    card.kind.textContent = t(sending ? 'prompts.sending' : wantsCode ? 'prompts.asksCode' : 'prompts.asks', { name });
    card.head.setAttribute('aria-label', t('prompts.title', { name }));
    card.quick.hidden = prompt.kind === 'unreachable';
    card.quickDeny.setAttribute('aria-label', `${t('prompts.deny')}: ${name}`);
    card.quickAllow.setAttribute('aria-label', `${t('prompts.allow')}: ${name}`);
    card.quickDeny.disabled = sending;
    card.quickAllow.disabled = sending;
    card.code.placeholder = t('prompts.code');
    card.code.setAttribute('aria-label', t('prompts.code'));
    card.deny.replaceChildren(createIcon('close'), t('prompts.deny'));
    card.allow.replaceChildren(createIcon('check'), t('prompts.allow'));
    card.icon.replaceChildren(createHostIcon(host));
    card.image.hidden = !prompt.image;
    const src = prompt.image ? `data:image/jpeg;base64,${prompt.image}` : '';
    if (src && card.image.src !== src) card.image.src = src;
    card.code.hidden = !wantsCode;
    card.code.disabled = sending;
    card.actions.hidden = prompt.kind === 'unreachable';
    card.deny.disabled = sending;
    card.allow.disabled = sending || (wantsCode && !card.code.value);
    const note = promptNote(entry);
    card.note.hidden = !note;
    card.note.textContent = note ? t(note, { name }) : '';
    card.note.classList.toggle('isError', Boolean(error) && !sending);
    card.note.classList.toggle('isAccent', sending);
  }

  function renderCards() {
    const hosts = getHosts();
    for (const [hostId, card] of cards) {
      if (hosts.some((h) => h.id === hostId) && states.get(hostId)?.prompt) continue;
      clearTimeout(card.timer);
      card.form.remove();
      cards.delete(hostId);
    }
    for (const host of hosts) {
      const prompt = states.get(host.id)?.prompt;
      if (!prompt) continue;
      let card = cards.get(host.id);
      if (!card) {
        card = createCard(host.id);
        cards.set(host.id, card);
        $('promptList').append(card.form);
      } else if (card.entry.prompt.id !== prompt.id) {
        card.code.value = '';
        setOpen(card, false);
      }
      card.entry = takePrompt(card.entry, prompt);
      renderCard(host.id);
    }
    $('promptsEmpty').hidden = cards.size > 0;
    onCount(cards.size);
  }

  function askForNotifications() {
    if (!setup.notifications) native?.openAlertsSetting?.('notifications');
  }

  function hostRow(host) {
    const { key, usable } = promptAccess(host, states.get(host.id)?.state, hostVersion(host), waitsForTailscale(host));
    const name = hostLabel(host);
    const row = element('div', 'settingRow');
    const icon = element('span', 'iconTile');
    icon.append(createHostIcon(host));
    const info = element('div', 'rowInfo');
    info.append(element('span', 'rowTitle', name), element('span', `rowSub ${ROW_TONES[key] || ''}`, t(key, { name })));
    const toggle = element('button', 'switch');
    toggle.type = 'button';
    toggle.setAttribute('role', 'switch');
    toggle.setAttribute('aria-checked', String(Boolean(host.alerts)));
    toggle.setAttribute('aria-label', name);
    // A PC that is off right now can still be chosen, and a chosen one can always be removed.
    toggle.disabled = !usable && !host.alerts;
    toggle.append(element('span', 'switchKnob'));
    toggle.onclick = () => {
      host.alerts = !host.alerts;
      saveData();
      renderHosts();
      if (host.alerts) askForNotifications();
    };
    row.append(icon, info, toggle);
    return row;
  }

  function renderHosts() {
    const hosts = getHosts().filter(canHavePrompts);
    $('promptHosts').hidden = hosts.length === 0;
    $('promptHostList').replaceChildren(...hosts.map(hostRow));
    const on = hosts.some((h) => h.alerts) || Boolean(runsInBackground?.());
    $('promptNotifyRow').hidden = !on || setup.notifications;
    $('promptBatteryRow').hidden = !on || !setup.notifications || setup.battery;
  }

  function render() {
    renderCards();
    renderHosts();
  }

  function takeStates(rawJson) {
    try {
      const rows = JSON.parse(rawJson);
      if (Array.isArray(rows)) states = new Map(rows.map((row) => [row.id, row]));
    } catch {}
    render();
  }

  function takeSetup(rawJson) {
    try {
      const next = JSON.parse(rawJson);
      setup = { notifications: next?.notifications !== false, battery: next?.battery !== false };
    } catch {}
    renderHosts();
  }

  window.__onPrompts = takeStates;
  window.__onAlertsSetup = takeSetup;
  window.__onPromptAnswer = (rawJson) => {
    try {
      const res = JSON.parse(rawJson);
      // After a reply that arrived, the PC reports the closed or the still open prompt.
      if (!res.ok) failed(res.host, res.prompt);
    } catch {}
  };

  return {
    render,
    askForNotifications,
    /** The language changed. The rest is written anew with render(). */
    relabel() {
      for (const hostId of cards.keys()) renderCard(hostId);
    },
    start() {
      $('promptNotifyBtn').onclick = () => native?.openAlertsSetting?.('notifications');
      $('promptBatteryBtn').onclick = () => native?.openAlertsSetting?.('battery');
      // Keep the field in view when the keyboard takes half of the screen.
      window.addEventListener?.('resize', () => {
        const field = [...cards.values()].find((card) => card.code === document.activeElement);
        field?.form.scrollIntoView({ block: 'end' });
      });
      if (native?.getAlertsSetup) takeSetup(native.getAlertsSetup());
      if (native?.getPrompts) takeStates(native.getPrompts());
      else render();
    },
  };
}
