import test from 'node:test';
import assert from 'node:assert/strict';
import {
  computeDockRect,
  normalizeStoredPosition,
  resolveDockSnap,
} from '../web/toolbar-dock.js';

const VP = { width: 1280, height: 800 };
const BAR = { width: 420, height: 52 };

test('resolveDockSnap snaps to all four corners when dragged near corners', () => {
  assert.deepEqual(
    resolveDockSnap({ left: 12, top: 10, ...BAR }, VP),
    { dock: 'top-left' },
  );
  assert.deepEqual(
    resolveDockSnap({ left: VP.width - BAR.width - 20, top: 14, ...BAR }, VP),
    { dock: 'top-right' },
  );
  assert.deepEqual(
    resolveDockSnap({ left: 18, top: VP.height - BAR.height - 10, ...BAR }, VP),
    { dock: 'bottom-left' },
  );
  assert.deepEqual(
    resolveDockSnap({ left: VP.width - BAR.width - 15, top: VP.height - BAR.height - 12, ...BAR }, VP),
    { dock: 'bottom-right' },
  );
});

test('resolveDockSnap snaps to top-center and bottom-center near horizontal center', () => {
  const centeredLeft = (VP.width - BAR.width) / 2;
  assert.deepEqual(
    resolveDockSnap({ left: centeredLeft + 25, top: 20, ...BAR }, VP),
    { dock: 'top-center' },
  );
  assert.deepEqual(
    resolveDockSnap({ left: centeredLeft - 30, top: VP.height - BAR.height - 16, ...BAR }, VP),
    { dock: 'bottom-center' },
  );
});

test('resolveDockSnap preserves free floating coordinates outside snap zones', () => {
  const res = resolveDockSnap({ left: 260, top: 320, ...BAR }, VP);
  assert.equal(res.dock, 'free');
  assert.ok(res.rx > 0 && res.rx < 1);
  assert.ok(res.ry > 0 && res.ry < 1);

  const rect = computeDockRect(res, BAR, VP);
  assert.ok(Math.abs(rect.left - 260) <= 1);
  assert.ok(Math.abs(rect.top - 320) <= 1);
});

test('resolveDockSnap falls back to top-center or bottom-center on narrow mobile viewports', () => {
  const mobileVp = { width: 390, height: 700 };
  const mobileBar = { width: 360, height: 54 };
  assert.deepEqual(
    resolveDockSnap({ left: 10, top: 80, ...mobileBar }, mobileVp),
    { dock: 'top-center' },
  );
  assert.deepEqual(
    resolveDockSnap({ left: 10, top: 520, ...mobileBar }, mobileVp),
    { dock: 'bottom-center' },
  );
});

test('computeDockRect places corners flush and keeps free positions clamped after resize', () => {
  assert.deepEqual(computeDockRect({ dock: 'top-left' }, BAR, VP), { left: 0, top: 0, ...BAR });
  assert.deepEqual(computeDockRect({ dock: 'top-right' }, BAR, VP), { left: VP.width - BAR.width, top: 0, ...BAR });
  assert.deepEqual(computeDockRect({ dock: 'bottom-left' }, BAR, VP), { left: 0, top: VP.height - BAR.height, ...BAR });
  assert.deepEqual(computeDockRect({ dock: 'bottom-right' }, BAR, VP), {
    left: VP.width - BAR.width,
    top: VP.height - BAR.height,
    ...BAR,
  });

  const clamped = computeDockRect({ dock: 'free', rx: 1, ry: 1 }, BAR, { width: 600, height: 400 });
  assert.ok(clamped.left >= 12 && clamped.left + BAR.width <= 600 - 12);
  assert.ok(clamped.top >= 12 && clamped.top + BAR.height <= 400 - 12);
});

test('normalizeStoredPosition rejects invalid values safely', () => {
  assert.deepEqual(normalizeStoredPosition(null), { dock: 'top-center' });
  assert.deepEqual(normalizeStoredPosition({ dock: 'unknown' }), { dock: 'top-center' });
  assert.deepEqual(normalizeStoredPosition({ dock: 'top-left' }), { dock: 'top-left' });
  assert.deepEqual(normalizeStoredPosition({ dock: 'free', rx: 5, ry: -2 }), {
    dock: 'free',
    rx: 1,
    ry: 0,
  });
});
