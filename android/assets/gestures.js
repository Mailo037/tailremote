// Swiping between the screens and pulling down to refresh.

const SWIPE_SHARE = 0.28; // of the width, for a slow swipe
const SWIPE_SPEED = 0.45; // px per ms, for a quick one
const SETTLE_MS = 230;
export const PULL_TRIGGER = 64;
const PULL_MAX = 112;
const PULL_HOLD = 56;
const GAP = 16; // between the top bar and the content

/**
 * The way a finger goes with its first movement: `swipe`, `pull`, or an empty string for scrolling.
 * A device row opens its own actions with a swipe, so the page stays where it is.
 */
export function gestureKind(dx, dy, atTop, onRow = false) {
  if (Math.abs(dx) > Math.abs(dy)) return onRow ? '' : 'swipe';
  return dy > 0 && atTop ? 'pull' : '';
}

/** -1 for the screen on the left, 1 for the one on the right, 0 to stay. */
export function swipeStep(dx, width, speed) {
  if (!dx) return 0;
  const quick = Math.abs(speed) > SWIPE_SPEED && Math.sign(speed) === Math.sign(dx);
  if (!quick && Math.abs(dx) < width * SWIPE_SHARE) return 0;
  return dx < 0 ? 1 : -1;
}

/** How far the page follows the finger. It gets harder to pull towards the end. */
export function pullDistance(dy) {
  return dy <= 0 ? 0 : PULL_MAX * (1 - Math.exp(-dy / (PULL_MAX * 1.4)));
}

/**
 * `current()` is the element of the visible screen, `neighbour(step)` the element next to it or null,
 * `show(step)` makes that one the visible screen. `refresh()` returns a promise.
 */
export function installGestures({ pager, indicator, current, neighbour, show, refresh }) {
  let touch = null;
  let refreshing = false;
  let settling = 0;
  let afterSettling = null;

  const move = (el, x) => { el.style.transform = x ? `translate3d(${x}px, 0, 0)` : ''; };

  /** Opens a gap below the top bar of the screen, with the indicator in its middle. */
  function setPull(screen, y) {
    const bar = screen.querySelector('.topBar');
    const top = bar.offsetTop + bar.offsetHeight;
    const share = Math.min(1, y / PULL_TRIGGER);
    screen.style.setProperty('--pull', `${y}px`);
    indicator.style.opacity = String(share);
    indicator.style.transform = `translateY(${top + (y + GAP) / 2}px) scale(${0.5 + share / 2}) rotate(${y * 3}deg)`;
    indicator.classList.toggle('ready', y >= PULL_TRIGGER);
  }

  /** Puts everything back at once. Also ends a movement that is still settling. */
  function reset() {
    clearTimeout(settling);
    settling = 0;
    afterSettling = null;
    pager.classList.remove('settling');
    for (const el of pager.querySelectorAll('.screen')) {
      move(el, 0);
      if (!refreshing) el.style.removeProperty('--pull');
      if (el !== current()) el.hidden = true;
    }
  }

  function settle(done) {
    pager.classList.add('settling');
    afterSettling = done;
    settling = setTimeout(finish, SETTLE_MS);
  }

  /** Ends a movement that is still settling, so that the next swipe starts from the new screen. */
  function finish() {
    afterSettling?.();
    reset();
  }

  function start(e) {
    if (settling) finish();
    touch = null;
    if (e.touches.length !== 1 || e.target.closest?.('input, textarea')) return;
    const { clientX, clientY } = e.touches[0];
    const onRow = Boolean(e.target.closest?.('.deviceSwipe'));
    touch = { onRow, x: clientX, y: clientY, kind: null, dx: 0, dy: 0, at: e.timeStamp, lastX: clientX, speed: 0 };
  }

  function follow(e) {
    if (!touch) return;
    if (e.touches.length !== 1) return cancel();
    const { clientX, clientY } = e.touches[0];
    touch.dx = clientX - touch.x;
    touch.dy = clientY - touch.y;
    if (touch.kind === null) {
      if (!touch.dx && !touch.dy) return;
      // The browser starts to scroll after the first movement that nobody stops.
      touch.kind = gestureKind(touch.dx, touch.dy, current().scrollTop <= 0, touch.onRow);
      if (touch.kind === 'pull' && refreshing) touch.kind = '';
      touch.screen = current();
    }
    if (!touch.kind) return;
    if (e.cancelable) e.preventDefault();
    const elapsed = Math.max(1, e.timeStamp - touch.at);
    touch.speed = touch.speed * 0.4 + ((clientX - touch.lastX) / elapsed) * 0.6;
    touch.at = e.timeStamp;
    touch.lastX = clientX;

    if (touch.kind === 'pull') {
      const y = pullDistance(touch.dy);
      setPull(touch.screen, y);
      return;
    }
    const step = touch.dx < 0 ? 1 : -1;
    const next = neighbour(step);
    if (touch.next && touch.next !== next) {
      touch.next.hidden = true;
      move(touch.next, 0);
    }
    touch.next = next;
    // At the end there is nothing to see, so the screen barely moves.
    move(touch.screen, next ? touch.dx : touch.dx * 0.2);
    if (next) {
      next.hidden = false;
      move(next, touch.dx + step * pager.clientWidth);
    }
  }

  function end(e) {
    const done = touch;
    touch = null;
    if (!done?.kind) return;
    if (done.kind === 'pull') return endPull(done);
    // A finger that rests before it lifts does not throw the screen.
    const speed = e.timeStamp - done.at > 80 ? 0 : done.speed;
    const step = done.next ? swipeStep(done.dx, pager.clientWidth, speed) : 0;
    const side = done.dx < 0 ? 1 : -1;
    const width = pager.clientWidth;
    if (step === side) {
      settle(() => show(step));
      move(done.screen, -step * width);
      move(done.next, 0.01);
    } else {
      settle();
      move(done.screen, 0);
      if (done.next) move(done.next, side * width);
    }
  }

  async function endPull({ dy, screen }) {
    const y = pullDistance(dy);
    pager.classList.add('settling');
    if (y >= PULL_TRIGGER && !refreshing) {
      refreshing = true;
      setPull(screen, PULL_HOLD);
      indicator.style.opacity = '1';
      indicator.classList.add('spinning');
      try {
        await refresh();
      } finally {
        refreshing = false;
        indicator.classList.remove('spinning');
      }
      if (touch) touch.kind = '';
      if (settling) finish();
      pager.classList.add('settling');
    }
    setPull(screen, 0);
    indicator.style.opacity = '0';
    clearTimeout(settling);
    settling = setTimeout(reset, SETTLE_MS);
  }

  function cancel() {
    if (!touch) return;
    const { kind, screen } = touch;
    touch = null;
    if (kind === 'pull') endPull({ dy: 0, screen });
    else if (kind) reset();
  }

  pager.addEventListener('touchstart', start, { passive: true });
  pager.addEventListener('touchmove', follow, { passive: false });
  pager.addEventListener('touchend', end);
  pager.addEventListener('touchcancel', cancel);
  return { reset };
}
