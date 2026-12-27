// The tooltip of every element with a `title`, instead of the one of the system.
// The same file as web/tooltip.js / hub/ui/tooltip.js, so change both together.
//
// While the pointer is on an element its `title` is empty, because the system would show it as well.

const DELAY_MS = 450;
/** Moving on to the next button shows its tooltip at once. */
const FOLLOW_MS = 300;
const GAP = 8;

/** The top left corner for a tooltip next to `box`, on the other side if there is no room. */
export function tooltipPlace(box, tip, view, beside = false) {
  const clamp = (value, size, space) => Math.max(GAP, Math.min(space - size - GAP, value));
  if (beside && box.right + GAP + tip.width + GAP <= view.width) {
    return { x: box.right + GAP, y: clamp((box.top + box.bottom - tip.height) / 2, tip.height, view.height) };
  }
  const below = box.bottom + GAP;
  const y = below + tip.height + GAP <= view.height ? below : box.top - GAP - tip.height;
  return { x: clamp((box.left + box.right - tip.width) / 2, tip.width, view.width), y: clamp(y, tip.height, view.height) };
}

/** Whether the element already shows this text in full. */
function isVisibleText(el, text) {
  if (el.innerText?.trim() !== text) return false;
  return ![el, ...el.querySelectorAll('*')].some((part) => part.scrollWidth > part.clientWidth + 1 && part.clientWidth);
}

/** Elements inside `[data-tip-beside]` have their tooltip at the right. */
export function installTooltips() {
  const tip = document.createElement('div');
  tip.className = 'tooltip';
  tip.setAttribute('role', 'tooltip');
  tip.hidden = true;

  let target = null;
  let text = '';
  let named = false;
  let timer = 0;
  let hiddenAt = -Infinity;

  const observer = new MutationObserver(() => {
    const next = target?.getAttribute('title');
    // Empty is what this module set. A missing title means that the element has no tooltip any more.
    if (next === '') return;
    if (next === null) {
      text = '';
      return release();
    }
    take(next);
    if (!tip.hidden) show();
  });

  function take(next) {
    text = next;
    target.setAttribute('title', '');
    observer.takeRecords();
    // Without the title, a button with only an icon would have no name.
    if (named || (!target.hasAttribute('aria-label') && !target.textContent.trim())) {
      named = true;
      target.setAttribute('aria-label', text);
    }
  }

  function hide() {
    clearTimeout(timer);
    if (!tip.hidden) hiddenAt = performance.now();
    tip.hidden = true;
  }

  function release() {
    hide();
    if (!target) return;
    observer.disconnect();
    if (text && target.getAttribute('title') === '') target.setAttribute('title', text);
    if (named) target.removeAttribute('aria-label');
    target = null;
    text = '';
    named = false;
  }

  function show() {
    if (!target?.isConnected || !text || isVisibleText(target, text)) return hide();
    // Only what is inside the fullscreen element is on the screen.
    (document.fullscreenElement || document.body).append(tip);
    tip.textContent = text;
    tip.hidden = false;
    const view = { width: innerWidth, height: innerHeight };
    const size = { width: tip.offsetWidth, height: tip.offsetHeight };
    const { x, y } = tooltipPlace(target.getBoundingClientRect(), size, view, Boolean(target.closest('[data-tip-beside]')));
    tip.style.left = `${Math.round(x)}px`;
    tip.style.top = `${Math.round(y)}px`;
  }

  function enter(from, now) {
    const el = from?.closest?.('[title]') || null;
    if (el === target) return;
    release();
    if (!el?.title) return;
    target = el;
    take(el.title);
    observer.observe(el, { attributes: true, attributeFilter: ['title'] });
    if (now || performance.now() - hiddenAt < FOLLOW_MS) show();
    else timer = setTimeout(show, DELAY_MS);
  }

  document.addEventListener('pointerover', (ev) => {
    if (ev.pointerType !== 'touch') enter(ev.target, false);
  });
  document.addEventListener('pointerout', (ev) => {
    if (!ev.relatedTarget) release();
  });
  document.addEventListener('focusin', (ev) => {
    if (ev.target.matches?.(':focus-visible') && ev.target.title) enter(ev.target, true);
  });
  document.addEventListener('focusout', (ev) => {
    if (ev.target === target) release();
  });
  for (const type of ['pointerdown', 'keydown', 'wheel', 'scroll']) {
    document.addEventListener(type, hide, { capture: true, passive: true });
  }
  window.addEventListener('blur', release);
}
