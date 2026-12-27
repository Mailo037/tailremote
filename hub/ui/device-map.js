import { createIcon } from './icons.js';
import { controlPoint, layoutMap, turnPlace } from './map-layout.js';
import { ringPosition } from './paths.js';

const SVG_NS = 'http://www.w3.org/2000/svg';
const STORAGE_PLACES = 'tailremote.hub.mapPlaces';
const STORAGE_TURN = 'tailremote.hub.mapTurn';
const SELF = '';
const EDGE = 12;
const NARROW = 460;
const DRIFT = 4;
const DRAG_START = 4;
const FRAME_MS = 32;
const SETTLE_MS = 110;
const MAX_HEIGHT = 4000;
const DOUBLE_CLICK_MS = 400;
const DOUBLE_CLICK_REACH = 8;

function loadPlaces() {
  try {
    const saved = JSON.parse(localStorage.getItem(STORAGE_PLACES) || '{}');
    return new Map(Object.entries(saved).filter(([, p]) => Number.isFinite(p?.x) && Number.isFinite(p?.y)));
  } catch {
    return new Map();
  }
}

function savePlaces(places) {
  try {
    localStorage.setItem(STORAGE_PLACES, JSON.stringify(Object.fromEntries(places)));
  } catch {}
}

function loadTurn() {
  try {
    return Number(localStorage.getItem(STORAGE_TURN)) || 0;
  } catch {
    return 0;
  }
}

function saveTurn(turn) {
  try {
    localStorage.setItem(STORAGE_TURN, String(turn));
  } catch {}
}

/**
 * The devices as floating nodes around this computer, with one line for each way to reach them.
 * `onSelect`, `onOpen` (a double click) and `onMenu` get the key of a device, `onPath` also the path. The key is empty beside
 * the devices. Dragging there turns the map.
 */
export function createDeviceMap(root, { onSelect, onOpen, onMenu, onPath }) {
  const svg = document.createElementNS(SVG_NS, 'svg');
  svg.setAttribute('class', 'map-lines');
  svg.setAttribute('aria-hidden', 'true');
  root.append(svg);
  svg.addEventListener('pointerdown', dragTurn);
  svg.addEventListener('click', () => {
    if (!svg.dataset.moved) onSelect('');
  });
  svg.addEventListener('contextmenu', (ev) => onMenu(SELF, ev.clientX, ev.clientY));

  // The first click opens the details, which moves the devices. So the second one counts by where the
  // pointer is, and not by what is below it by then.
  let lastClick = null;
  root.addEventListener('click', (ev) => {
    const last = lastClick;
    lastClick = null;
    if (!ev.detail) return;
    if (last && ev.timeStamp - last.time < DOUBLE_CLICK_MS && Math.hypot(ev.clientX - last.x, ev.clientY - last.y) < DOUBLE_CLICK_REACH) {
      ev.stopPropagation();
      onOpen(last.key);
      return;
    }
    const el = ev.target.closest('.map-node');
    if (el?.dataset.key && !el.dataset.moved) lastClick = { key: el.dataset.key, time: ev.timeStamp, x: ev.clientX, y: ev.clientY };
  }, true);

  const calm = matchMedia('(prefers-reduced-motion: reduce)');
  /** Where the user put a device, as fractions of the free space from the middle. */
  const places = loadPlaces();
  let turn = loadTurn();
  const nodes = new Map();
  const lines = new Map();
  let bounds = { width: 0, height: 0 };
  let shown = false;
  let frame = 0;
  let lastFrame = 0;
  let drag = null;

  function createNode(key) {
    const el = document.createElement('button');
    el.type = 'button';
    el.className = 'map-node';
    el.dataset.key = key;
    const icon = document.createElement('span');
    icon.className = 'row-icon';
    const name = document.createElement('span');
    name.className = 'map-name';
    const sub = document.createElement('span');
    sub.className = 'map-sub';
    el.append(icon, name, sub);
    root.append(el);

    const node = { key, el, icon, name, sub, iconKey: '', home: { x: 0, y: 0 }, phase: Math.random() * 6.28, goal: null, at: null, w: 0, h: 0 };
    el.addEventListener('pointerdown', (ev) => dragNode(ev, node));
    if (key !== SELF) {
      el.addEventListener('click', () => {
        if (!el.dataset.moved) onSelect(key);
      });
    }
    el.addEventListener('contextmenu', (ev) => onMenu(key, ev.clientX, ev.clientY));
    nodes.set(key, node);
    return node;
  }

  /** A line from this computer, or between two other devices if `from` is set. Only the first can be chosen. */
  function createLine(id, key, path, from = SELF) {
    const curve = document.createElementNS(SVG_NS, 'path');
    svg.append(curve);
    const label = document.createElement(path ? 'button' : 'span');
    label.className = 'map-path';
    if (path) {
      label.type = 'button';
      label.addEventListener('click', () => onPath(key, path));
    }
    root.append(label);
    const line = { key, from, curve, label, goal: null, at: null, w: 0, h: 0, side: 0 };
    lines.set(id, line);
    return line;
  }

  /** Draws a line above the others. Moving it drops its old style, which the fade starts from. */
  function raise(curve) {
    svg.append(curve);
    void getComputedStyle(curve).stroke;
  }

  function removeMissing(map, keep, elements) {
    for (const [id, item] of map) {
      if (keep.has(id)) continue;
      for (const name of elements) item[name].remove();
      map.delete(id);
    }
  }

  function setIcon(node, { icon, customImage }) {
    const iconKey = customImage || icon;
    if (node.iconKey === iconKey) return;
    node.iconKey = iconKey;
    if (!customImage) return node.icon.replaceChildren(createIcon(icon));
    const img = document.createElement('img');
    img.src = customImage;
    img.alt = '';
    img.draggable = false;
    node.icon.replaceChildren(img);
  }

  /**
   * `self` and each device: `{ key, name, sub, icon, offline, active, selected, paths }`.
   * Each path: `{ id, label, title, used, dead }`.
   * `links` are lines between two other devices: `{ from, to, paths }`, with paths as above.
   */
  function update(self, devices, links = []) {
    const all = [{ ...self, key: SELF, paths: [] }, ...devices];
    const wantedLines = new Set();
    root.classList.toggle('has-selection', devices.some((device) => device.selected));
    all.forEach((device, index) => {
      const node = nodes.get(device.key) || createNode(device.key);
      node.home = index ? ringPosition(index - 1, devices.length) : { x: 0, y: 0 };
      setIcon(node, device.icon);
      node.name.textContent = device.name;
      node.sub.textContent = device.sub || '';
      node.sub.hidden = !device.sub;
      node.el.classList.toggle('is-self', device.key === SELF);
      node.el.classList.toggle('is-offline', Boolean(device.offline));
      node.el.classList.toggle('is-active', Boolean(device.active));
      if (device.key !== SELF) node.el.setAttribute('aria-pressed', String(Boolean(device.selected)));

      device.paths.forEach((path, i) => {
        const id = `${device.key} ${path.id}`;
        wantedLines.add(id);
        const line = lines.get(id) || createLine(id, device.key, path.id);
        line.side = device.paths.length > 1 ? i * 2 - 1 : 0;
        const kind = `${path.used ? ' is-used' : ''}${path.dead ? ' is-dead' : ''}${device.active && path.used ? ' is-active' : ''}${device.selected ? ' is-selected' : ''}`;
        if (device.selected && !line.curve.classList.contains('is-selected')) raise(line.curve);
        line.curve.setAttribute('class', `map-line${kind}`);
        line.label.className = `map-path${kind}`;
        line.label.textContent = path.label;
        line.label.title = path.title;
        line.label.hidden = !path.label;
        line.label.setAttribute('aria-pressed', String(Boolean(path.used)));
      });
    });
    const selected = devices.find((device) => device.selected)?.key;
    for (const { from, to, paths } of links) {
      paths.forEach((path, i) => {
        const id = `${from} ${to} ${path.id} link`;
        wantedLines.add(id);
        const line = lines.get(id) || createLine(id, to, '', from);
        line.side = paths.length > 1 ? i * 2 - 1 : 0;
        const kind = ` is-link${path.used ? ' is-used' : ''}${path.dead ? ' is-dead' : ''}${selected === from || selected === to ? ' is-selected' : ''}`;
        line.curve.setAttribute('class', `map-line${kind}`);
        line.label.className = `map-path${kind}`;
        line.label.textContent = path.label;
        line.label.title = path.title;
      });
    }
    removeMissing(nodes, new Set(all.map((d) => d.key)), ['el']);
    removeMissing(lines, wantedLines, ['curve', 'label']);
    measure();
  }

  /** Reads all sizes at once, so that drawing a frame never has to ask for the layout. */
  function measure() {
    root.style.minHeight = '';
    bounds = { width: root.clientWidth, height: root.clientHeight };
    if (!bounds.width || !bounds.height) return;
    for (const node of nodes.values()) {
      node.w = node.el.offsetWidth;
      node.h = node.el.offsetHeight;
    }
    for (const line of lines.values()) {
      line.w = line.label.offsetWidth;
      line.h = line.label.offsetHeight;
    }
    fit();
  }

  /** Puts everything in its place. A full map grows, and the page scrolls. */
  function fit() {
    const { height } = bounds;
    while (!arrange() && bounds.height < MAX_HEIGHT) bounds.height += 40;
    if (bounds.height > height) root.style.minHeight = `${bounds.height}px`;
    svg.setAttribute('viewBox', `0 0 ${bounds.width} ${bounds.height}`);
    // Without a running animation everything is there at once.
    if (!frame) draw(performance.now(), 1);
  }

  function reach(node) {
    return {
      x: Math.max(1, bounds.width / 2 - node.w / 2 - EDGE),
      y: Math.max(1, bounds.height / 2 - node.h / 2 - EDGE),
    };
  }

  /** Where a device wants to be. This computer stays the one everything turns around. */
  function placeOf(node) {
    const place = places.get(node.key) || homeOf(node);
    return node.key === SELF ? place : turnPlace(place, turn);
  }

  /** Decides where everything goes. False if there is not enough room. */
  function arrange() {
    const rank = (node) => (drag?.node === node ? 0 : node.key === SELF ? 1 : places.has(node.key) ? 2 : 3);
    const wanted = [...nodes.values()]
      .sort((a, b) => rank(a) - rank(b))
      .map((node) => {
        const space = reach(node);
        const place = placeOf(node);
        const limit = (value) => Math.max(-1, Math.min(1, value));
        return {
          key: node.key,
          w: node.w,
          h: node.h,
          x: bounds.width / 2 + limit(place.x) * space.x,
          y: bounds.height / 2 + limit(place.y) * space.y,
        };
      });
    const labels = [...lines]
      .filter(([, line]) => line.w)
      .map(([id, { key, from, w, h, side }]) => ({ id, key, from, w, h, side }));
    const spots = layoutMap(bounds, wanted, labels, SELF);
    if (!spots) return false;
    for (const [key, spot] of spots.nodes) nodes.get(key).goal = spot;
    for (const [id, line] of lines) line.goal = spots.labels.get(id) || null;
    return true;
  }

  /** Moves an item towards its goal. `share` is 1 to be there at once. */
  function approach(item, share) {
    const { x, y } = item.goal;
    item.at = item.at ? { x: item.at.x + (x - item.at.x) * share, y: item.at.y + (y - item.at.y) * share } : { x, y };
  }

  function draw(now, share) {
    if (!bounds.width || !bounds.height) return;
    const drift = calm.matches ? 0 : DRIFT;
    for (const node of nodes.values()) {
      if (!node.goal) return;
      const held = drag?.node === node;
      approach(node, held ? 1 : share);
      const t = now / 1000 + node.phase * 10;
      node.drift = held ? { x: 0, y: 0 } : { x: Math.sin(t * 0.55) * drift, y: Math.cos(t * 0.43) * drift };
      node.x = node.at.x + node.drift.x;
      node.y = node.at.y + node.drift.y;
      node.el.style.transform = `translate(${(node.x - node.w / 2).toFixed(1)}px, ${(node.y - node.h / 2).toFixed(1)}px)`;
    }
    for (const line of lines.values()) {
      const from = nodes.get(line.from);
      const node = nodes.get(line.key);
      if (!line.goal) {
        line.curve.setAttribute('d', `M${from.x.toFixed(1)} ${from.y.toFixed(1)}L${node.x.toFixed(1)} ${node.y.toFixed(1)}`);
        continue;
      }
      approach(line, share);
      const label = {
        x: line.at.x + (from.drift.x + node.drift.x) / 2,
        y: line.at.y + (from.drift.y + node.drift.y) / 2,
      };
      const control = controlPoint(from, node, label);
      const curve = [from.x, from.y, control.x, control.y, node.x, node.y].map((n) => n.toFixed(1));
      line.curve.setAttribute('d', `M${curve[0]} ${curve[1]}Q${curve[2]} ${curve[3]} ${curve[4]} ${curve[5]}`);
      line.label.style.transform = `translate(${(label.x - line.w / 2).toFixed(1)}px, ${(label.y - line.h / 2).toFixed(1)}px)`;
    }
  }

  function tick(now) {
    frame = requestAnimationFrame(tick);
    const passed = now - lastFrame;
    if (passed < (drag ? 0 : FRAME_MS)) return;
    lastFrame = now;
    draw(now, 1 - Math.exp(-Math.min(passed, 100) / SETTLE_MS));
  }

  /** A narrow map has more room above and below than at the sides. */
  function homeOf({ home }) {
    return bounds.width < NARROW ? { x: home.y, y: home.x } : home;
  }

  /** Nothing moves while nobody looks: this computer may be busy streaming its screen. */
  function schedule() {
    const run = shown && !calm.matches && !document.hidden && document.hasFocus();
    if (run && !frame) frame = requestAnimationFrame(tick);
    if (!run && frame) {
      cancelAnimationFrame(frame);
      frame = 0;
    }
  }

  /** Follows the pointer from a press on `el` until it is let go. */
  function follow(ev, el, onMove, onEnd) {
    if (ev.button !== 0 || drag) return;
    el.setPointerCapture(ev.pointerId);
    const start = { x: ev.clientX, y: ev.clientY };
    let moved = false;
    const move = (e) => {
      if (!moved && Math.hypot(e.clientX - start.x, e.clientY - start.y) < DRAG_START) return;
      if (!moved) el.classList.add('is-dragged');
      moved = true;
      onMove(e.clientX - start.x, e.clientY - start.y, e);
      fit();
    };
    const end = () => {
      el.removeEventListener('pointermove', move);
      el.removeEventListener('pointerup', end);
      el.removeEventListener('pointercancel', end);
      el.classList.remove('is-dragged');
      if (moved) onEnd();
      drag = null;
      if (moved) measure();
      // The click after a drag does not select anything.
      el.dataset.moved = moved ? '1' : '';
    };
    el.addEventListener('pointermove', move);
    el.addEventListener('pointerup', end);
    el.addEventListener('pointercancel', end);
  }

  /** Turns a spot back into a place, so that a device stays there when the map is turned. */
  function keepPlace(node, spot) {
    const space = reach(node);
    const place = { x: (spot.x - bounds.width / 2) / space.x, y: (spot.y - bounds.height / 2) / space.y };
    places.set(node.key, node.key === SELF ? place : turnPlace(place, -turn));
  }

  function dragNode(ev, node) {
    const start = node.goal;
    follow(ev, node.el, (dx, dy) => {
      drag = { node };
      const space = reach(node);
      const within = (value, middle, half) => Math.max(middle - half, Math.min(middle + half, value));
      keepPlace(node, {
        x: within(start.x + dx, bounds.width / 2, space.x),
        y: within(start.y + dy, bounds.height / 2, space.y),
      });
    }, () => {
      // Whatever made room for this one stays where it went.
      for (const other of nodes.values()) if (places.has(other.key)) keepPlace(other, other.goal);
      savePlaces(places);
    });
  }

  function dragTurn(ev) {
    const box = root.getBoundingClientRect();
    const angleAt = (e) => Math.atan2(e.clientY - box.top - bounds.height / 2, e.clientX - box.left - bounds.width / 2);
    let last = angleAt(ev);
    follow(ev, svg, (dx, dy, e) => {
      drag = {};
      const angle = angleAt(e);
      turn += Math.atan2(Math.sin(angle - last), Math.cos(angle - last));
      last = angle;
    }, () => {
      saveTurn(turn);
    });
  }

  new ResizeObserver(measure).observe(root);
  calm.addEventListener('change', schedule);
  document.addEventListener('visibilitychange', schedule);
  window.addEventListener('focus', schedule);
  window.addEventListener('blur', schedule);

  return {
    update,
    /** Everything goes back to where it was before the user moved it. */
    reset() {
      places.clear();
      turn = 0;
      savePlaces(places);
      saveTurn(turn);
      measure();
    },
    show(on) {
      if (shown === on) return;
      shown = on;
      schedule();
    },
  };
}
