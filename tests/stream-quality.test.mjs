import test from 'node:test';
import assert from 'node:assert/strict';
import { canReuseVideoOffer, videoTarget } from '../web/display-mode.js';

const small = { pixelWidth: 1920, pixelHeight: 1080 };
const large = { pixelWidth: 2560, pixelHeight: 1440 };
const auto = { fps: 60, view: 'fit', dataSaver: false };
const saver = { ...auto, fps: 30, dataSaver: true };

test('switching monitors or leaving Data Saver rechecks a higher decoding budget', () => {
  const first = videoTarget(true, small, auto);
  const second = videoTarget(true, large, auto);
  assert.deepEqual(first.maxSize, second.maxSize);
  assert.equal(canReuseVideoOffer(first, second), false);
  assert.equal(canReuseVideoOffer(second, first), true);
  assert.equal(canReuseVideoOffer(second, videoTarget(true, large, { ...auto, fps: 120 })), false);
  assert.equal(canReuseVideoOffer(videoTarget(false, small, saver), videoTarget(false, small, auto)), false);
  assert.equal(canReuseVideoOffer(second, videoTarget(true, large, saver)), false);
});

test('desktop 1:1 keeps the original pixels even on a smaller screen', () => {
  globalThis.window = { innerWidth: 1280, innerHeight: 720, devicePixelRatio: 1.5 };
  try {
    const fit = videoTarget(false, large, auto);
    const actual = videoTarget(false, large, { ...auto, view: 'actual' });
    assert.deepEqual(fit, { ...small, fps: 60, maxSize: { maxWidth: 1920, maxHeight: 1080 } });
    assert.deepEqual(actual, { ...large, fps: 60, maxSize: null });
    assert.equal(canReuseVideoOffer(fit, actual), false);
    assert.equal(canReuseVideoOffer(actual, fit), false);
    assert.equal(canReuseVideoOffer(fit, videoTarget(false, small, { ...auto, view: 'actual' })), true);
    assert.equal(videoTarget(false, large, { ...saver, view: 'actual' }).pixelWidth, 1920);
  } finally {
    delete globalThis.window;
  }
});

test('decoder probes use the fitted picture and respect touch orientation and Data Saver', () => {
  const portrait = { pixelWidth: 2880, pixelHeight: 5120 };
  assert.deepEqual(videoTarget(true, portrait, auto), {
    pixelWidth: 2160, pixelHeight: 3840, fps: 60, maxSize: { maxWidth: 2160, maxHeight: 3840 },
  });
  assert.deepEqual(videoTarget(true, portrait, saver), {
    pixelWidth: 1080, pixelHeight: 1920, fps: 30, maxSize: { maxWidth: 1080, maxHeight: 1920 },
  });
});
