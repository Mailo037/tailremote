// The card "Share this screen" (beta). ScreenShareService.java does the work.

/** What the card shows for a state from the app: `{ sub, vars, facts, active }`. No DOM. */
export function shareView(state) {
  if (!state?.active) return { sub: state?.failed ? 'share.failed' : 'share.idle', facts: [], active: false };
  const links = Array.isArray(state.links) ? state.links : [];
  const facts = links.map((link) => ({ label: 'share.kind.' + link.kind, value: 'http://' + link.address }));
  if (facts.length) facts.push({ label: 'share.code', value: String(state.code || ''), code: true });
  if (state.viewer) return { sub: 'share.watched', vars: { name: state.viewer }, facts, active: true };
  return { sub: facts.length ? 'share.waiting' : 'share.offline', facts, active: true };
}

export function createShareCard({ t, $, native }) {
  let last = {};

  function update(state) {
    last = state;
    const view = shareView(state);
    $('shareGroup').hidden = !state?.supported;
    $('shareIcon').classList.toggle('isActive', view.active);
    $('shareSub').textContent = t(view.sub, view.vars);
    $('shareSub').classList.toggle('isError', view.sub === 'share.failed');
    $('shareFacts').hidden = view.facts.length === 0;
    $('shareFacts').replaceChildren(...view.facts.flatMap((fact) => {
      const label = document.createElement('dt');
      label.textContent = t(fact.label);
      const value = document.createElement('dd');
      value.textContent = fact.value;
      value.classList.toggle('shareCode', Boolean(fact.code));
      return [label, value];
    }));
    $('shareStart').hidden = view.active;
    $('shareNewCode').hidden = $('shareStop').hidden = !view.active;
  }

  return {
    update,
    /** After the language changed. */
    relabel: () => update(last),
    start() {
      $('shareStart').onclick = () => native?.startShare?.();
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
