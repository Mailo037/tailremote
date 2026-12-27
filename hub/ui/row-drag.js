// Two rows that trade places when one is dragged over the other.

const DRAG_START = 4;

/** How far the held row goes: never past the place of the other one. `room` is negative upwards. */
export function heldOffset(moved, room) {
  return room < 0 ? Math.max(room, Math.min(0, moved)) : Math.min(room, Math.max(0, moved));
}

/** `rows` are the two rows from top to bottom. `onSwap` is called once after they traded places. */
export function makeSwappable(rows, onSwap) {
  rows.forEach((row, index) => {
    const other = rows[1 - index];
    row.classList.add('is-draggable');
    row.addEventListener('pointerdown', (ev) => {
      if (ev.button !== 0 || ev.target.closest('button, [data-secret]')) return;
      const down = index === 0;
      const room = down ? other.offsetHeight : -other.offsetHeight;
      const otherRoom = down ? -row.offsetHeight : row.offsetHeight;
      let dragging = false;
      let swapped = false;
      row.setPointerCapture(ev.pointerId);

      const move = (e) => {
        const moved = e.clientY - ev.clientY;
        if (!dragging && Math.abs(moved) < DRAG_START) return;
        dragging = true;
        row.classList.add('is-held');
        other.classList.add('is-moving');
        const offset = heldOffset(moved, room);
        swapped = Math.abs(offset) > Math.abs(room) / 2;
        row.style.transform = `translateY(${offset}px)`;
        other.style.transform = swapped ? `translateY(${otherRoom}px)` : '';
      };
      const end = (e) => {
        row.removeEventListener('pointermove', move);
        row.removeEventListener('pointerup', end);
        row.removeEventListener('pointercancel', end);
        row.classList.remove('is-held');
        if (swapped && e.type === 'pointerup') return onSwap();
        row.classList.add('is-moving');
        row.style.transform = '';
        other.style.transform = '';
      };
      row.addEventListener('pointermove', move);
      row.addEventListener('pointerup', end);
      row.addEventListener('pointercancel', end);
    });
  });
}
