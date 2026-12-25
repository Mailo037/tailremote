import { t } from './i18n.js';

// Windows needs a moment to check a password and close its prompt.
const ANSWER_TIMEOUT_MS = 6000;

/**
 * Card for the Windows approval prompt (User Account Control) of the host.
 * The host types the code into the prompt. It is not stored here or there.
 */
export function installUacCard({ $, send, getHostName, restoreStageFocus }) {
  const card = $('uacCard');
  const code = $('uacCode');
  const note = $('uacNote');
  const allow = $('uacAllow');
  const deny = $('uacDeny');
  let prompt = 'none';
  let answerTimer = 0;

  function setBusy(busy) {
    clearTimeout(answerTimer);
    answerTimer = 0;
    card.setAttribute('aria-busy', String(busy));
    code.disabled = busy;
    allow.disabled = busy;
    deny.disabled = busy;
  }

  function setNote(text, isError = false) {
    note.textContent = text;
    note.hidden = !text;
    note.classList.toggle('error', isError);
  }

  function update(next) {
    if (next === prompt) return;
    const hadFocus = card.contains(document.activeElement);
    prompt = next;
    code.value = '';
    setBusy(false);
    const open = next !== 'none';
    const answerable = next === 'confirm' || next === 'credentials';
    card.hidden = !open;
    code.hidden = next !== 'credentials';
    $('uacActions').hidden = !answerable;
    if (next === 'unreachable') setNote(t('uac.unreachable', { name: getHostName() }));
    else setNote(next === 'credentials' ? t('uac.codeNote', { name: getHostName() }) : '');
    if (next === 'credentials') code.focus({ preventScroll: true });
    else if (hadFocus) restoreStageFocus();
  }

  function answer(isAllowed) {
    if (answerTimer || (prompt !== 'confirm' && prompt !== 'credentials')) return;
    if (isAllowed && prompt === 'credentials' && !code.value) {
      code.focus();
      return;
    }
    const sent = send({ type: 'uac', allow: isAllowed, code: isAllowed ? code.value : '' });
    code.value = '';
    if (!sent) return;
    setBusy(true);
    answerTimer = setTimeout(() => {
      setBusy(false);
      setNote(t('uac.retry'), true);
      if (prompt === 'credentials') code.focus({ preventScroll: true });
    }, ANSWER_TIMEOUT_MS);
  }

  card.addEventListener('submit', (event) => {
    event.preventDefault();
    answer(true);
  });
  deny.addEventListener('click', () => answer(false));

  return { update, hide: () => update('none') };
}
