// The card "Share this screen" (beta). ScreenShareService.java does the work.

/** What the card shows for a state from the app: `{ sub, vars, facts, active }`. No DOM. */
export function shareView(state) {
  if (!state?.active) return { sub: state?.failed ? 'share.failed' : 'share.idle', facts: [], active: false };
  const links = Array.isArray(state.links) ? state.links : [];
  const facts = links.map((link) => ({ label: 'share.kind.' + link.kind, value: 'http://' + link.address }));
  if (facts.length) facts.push({ label: 'share.code', value: String(state.code || ''), code: true });
  // PCs that list this phone need neither the address nor the code.
  const names = facts.length && Array.isArray(state.told) ? state.told : [];
  const told = names.length ? { told: true } : {};
  if (state.viewer) return { sub: 'share.watched', vars: { name: state.viewer }, facts, active: true, ...told };
  if (names.length) return { sub: 'share.told', vars: { names: names.join(', ') }, facts, active: true, ...told };
  return { sub: facts.length ? 'share.waiting' : 'share.offline', facts, active: true };
}

/** The phones that share their screen, as `{ id, name, url }`, from the answers of all PCs. No DOM. */
export function readSharedPhones(lists) {
  const found = new Map();
  for (const phone of lists.flat()) {
    if (typeof phone?.id !== 'string' || !/^http:\/\/\d{1,3}(\.\d{1,3}){3}:\d{4,5}\/t\/[0-9A-Z]{4,32}$/.test(phone.url)) continue;
    // Two PCs can know the same phone under different ids, but it has only one code.
    const code = phone.url.split('/t/')[1];
    if (!found.has(code)) found.set(code, { id: phone.id, name: String(phone.name || 'Android').slice(0, 64), url: phone.url });
  }
  return [...found.values()];
}

export function createShareCard({ t, $, native }) {
  let last = {};
  let manual = false;

  function update(state) {
    last = state;
    const view = shareView(state);
    $('shareGroup').hidden = !state?.supported;
    $('shareIcon').classList.toggle('isActive', view.active);
    $('shareSub').textContent = t(view.sub, view.vars);
    $('shareSub').classList.toggle('isError', view.sub === 'share.failed');
    if (!view.active) manual = false;
    const showFacts = view.facts.length > 0 && (!view.told || manual);
    $('shareManual').hidden = !view.told;
    $('shareManual').setAttribute('aria-expanded', String(showFacts));
    $('shareFacts').hidden = !showFacts;
    $('shareFacts').replaceChildren(...view.facts.flatMap((fact) => {
      const label = document.createElement('dt');
      label.textContent = t(fact.label);
      const value = document.createElement('dd');
      value.textContent = fact.value;
      value.classList.toggle('shareCode', Boolean(fact.code));
      return [label, value];
    }));
    $('shareStart').hidden = view.active;
    $('shareControl').hidden = !view.active || Boolean(state?.control);
    $('shareStop').hidden = !view.active;
    $('shareNewCode').hidden = !view.active || (view.told && !manual);
  }

  return {
    update,
    /** After the language changed. */
    relabel: () => update(last),
    start() {
      $('shareStart').onclick = () => native?.startShare?.();
      $('shareControl').onclick = () => native?.openRemoteControlSettings?.();
      $('shareManual').onclick = () => {
        manual = !manual;
        update(last);
      };
      $('shareStop').onclick = () => native?.stopShare?.();
      $('shareNewCode').onclick = () => native?.newShareCode?.();
      try {
        update(JSON.parse(native?.getShare?.() || '{}'));
      } catch {
        update({});
      }
    },
  };
}
