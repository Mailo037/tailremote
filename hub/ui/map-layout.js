// Finds a place for everything on the device map, so that nothing covers anything else.
// Pure functions, no DOM. All positions are the middle of a box.
import { labelSpread, visibleMiddle } from './paths.js';

/** Space around the edge of the map. */
const EDGE = 12;
/** Boxes drift up to 4px on their own, so two of them come up to 8px closer. */
const NODE_GAP = 18;
const LABEL_GAP = 12;
/** Two boxes that just touch are still apart. */
const ROUNDING = 1e-6;

/** The free value nearest to `wanted` between `low` and `high`, or `null`. `blocked` are [from, to]. */
function nearestGap(wanted, low, high, blocked) {
  let from = wanted;
  let to = wanted;
  const sorted = blocked.sort((a, b) => a[0] - b[0]);
  // Everything that is blocked around `wanted` without a gap in between.
  for (const [start, end] of sorted) if (start < to && end > to) to = end;
  for (const [start, end] of sorted.sort((a, b) => b[1] - a[1])) if (end > from && start < from) from = start;
  const free = [from, to].filter((value) => value >= low && value <= high);
  return free.length ? free.reduce((a, b) => (Math.abs(a - wanted) <= Math.abs(b - wanted) ? a : b)) : null;
}

/** The free place nearest to where a box wants to be, or `null` if the map is full. */
function nearestFree(box, placed, bounds, gap) {
  const left = EDGE + box.w / 2;
  const top = EDGE + box.h / 2;
  const right = bounds.width - left;
  const bottom = bounds.height - top;
  if (right < left || bottom < top) return null;
  const x = Math.max(left, Math.min(right, box.x));
  const y = Math.max(top, Math.min(bottom, box.y));
  const taken = placed.map((o) => ({ x: o.x, y: o.y, w: (o.w + box.w) / 2 + gap, h: (o.h + box.h) / 2 + gap }));
  // The nearest free place is level with the wanted one or touches the side of something.
  const columns = [x, left, right, ...taken.flatMap((o) => [o.x - o.w, o.x + o.w])]
    .filter((value) => value >= left && value <= right)
    .sort((a, b) => Math.abs(a - x) - Math.abs(b - x));
  let best = null;
  let bestDistance = Infinity;
  for (const cx of columns) {
    if (Math.abs(cx - x) >= bestDistance) break;
    const blocked = taken.filter((o) => Math.abs(o.x - cx) < o.w - ROUNDING).map((o) => [o.y - o.h, o.y + o.h]);
    const cy = nearestGap(y, top, bottom, blocked);
    const distance = cy === null ? Infinity : Math.hypot(cx - x, cy - y);
    if (distance < bestDistance) {
      best = { x: cx, y: cy };
      bestDistance = distance;
    }
  }
  return best;
}

/**
 * `nodes` are `{ key, w, h, x, y }` in order of importance: the first ones stay where they want to
 * be. `labels` are `{ id, key, w, h, side }`, where `side` is -1 or 1 for two lines to the same
 * device. `self` is the key of the node all lines start at. `null` means that the map is too small.
 */
export function layoutMap(bounds, nodes, labels, self) {
  const placed = [];
  const nodeAt = new Map();
  const labelAt = new Map();
  const put = (box, gap) => {
    const free = nearestFree(box, placed, bounds, gap);
    if (!free) return null;
    placed.push({ w: box.w, h: box.h, ...free });
    return placed.at(-1);
  };
  for (const node of nodes) {
    const spot = put(node, NODE_GAP);
    if (!spot) return null;
    nodeAt.set(node.key, spot);
  }
  const from = nodeAt.get(self);
  for (const label of labels) {
    const to = nodeAt.get(label.key);
    const dx = to.x - from.x;
    const dy = to.y - from.y;
    const length = Math.hypot(dx, dy) || 1;
    const bend = label.side * labelSpread(dx, dy, label.w, label.h, LABEL_GAP);
    const share = visibleMiddle(dx, dy, from, to);
    const x = from.x + dx * share - (dy / length) * bend;
    const y = from.y + dy * share + (dx / length) * bend;
    const spot = put({ w: label.w, h: label.h, x, y }, LABEL_GAP);
    if (!spot) return null;
    labelAt.set(label.id, spot);
  }
  return { nodes: nodeAt, labels: labelAt };
}

/** The control point of a curve from `a` to `b` that passes through `p`. */
export function controlPoint(a, b, p) {
  const dx = b.x - a.x;
  const dy = b.y - a.y;
  const along = ((p.x - a.x) * dx + (p.y - a.y) * dy) / (dx * dx + dy * dy || 1);
  const t = Math.max(0.3, Math.min(0.7, along));
  const at = (from, to, through) => (through - (1 - t) ** 2 * from - t ** 2 * to) / (2 * t * (1 - t));
  return { x: at(a.x, b.x, p.x), y: at(a.y, b.y, p.y) };
}

/** A place on the map, turned around the middle. Places are fractions of the space (-1 to 1). */
export function turnPlace({ x, y }, angle) {
  const cos = Math.cos(angle);
  const sin = Math.sin(angle);
  return { x: x * cos - y * sin, y: x * sin + y * cos };
}

/**
 * The small network map above the device list, in percent: this computer in a row of its own, up to
 * three devices in a row below it, and with more devices another row above it.
 * The same layout as `networkMapLayout` in android/assets/launcher.js.
 */
export function networkMapLayout(count) {
  const above = count > 3 ? Math.ceil(count / 2) : 0;
  const rows = above ? 3 : 2;
  const line = (n, row) => Array.from({ length: n }, (_, i) => [
    n === 1 ? 50 : n === 2 ? 25 + i * 50 : 17 + i * 33,
    ((row + 0.5) * 100) / rows,
  ]);
  return {
    rows,
    self: line(1, above ? 1 : 0)[0],
    devices: [...line(above, 0), ...line(count - above, rows - 1)],
  };
}
