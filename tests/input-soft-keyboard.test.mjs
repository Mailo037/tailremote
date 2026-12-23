import test from 'node:test';
import assert from 'node:assert/strict';
import { installSoftKeyboard } from '../web/input-soft-keyboard.js';

function fakeInput() {
  const listeners = new Map();
  return {
    value: '\u200b',
    addEventListener(type, listener) {
      listeners.set(type, listener);
    },
    setSelectionRange() {},
    dispatch(type, event = {}) {
      listeners.get(type)?.({ cancelable: false, ...event });
    },
  };
}

function setup() {
  const softKeyboard = fakeInput();
  const text = [];
  const keys = [];
  const input = installSoftKeyboard({
    stage: { focus() {} },
    softKeyboard,
    latched: new Set(),
    modifiers: () => 0,
    send: (message) => text.push(message.text),
    transmit() {},
    enqueue() {},
    paste() {},
    keyTap: (code) => keys.push(code),
  });
  return { softKeyboard, input, text, keys };
}

test('soft keyboard drops stale Samsung IME composition prefixes', () => {
  const { softKeyboard, text } = setup();

  softKeyboard.dispatch('focus');
  softKeyboard.value = '\u200b1';
  softKeyboard.dispatch('input', { inputType: 'insertText' });

  softKeyboard.value = '\u200b12';
  softKeyboard.dispatch('compositionstart');
  softKeyboard.value = '\u200b123';
  softKeyboard.dispatch('compositionend');
  softKeyboard.dispatch('input', { inputType: 'insertFromComposition' });

  assert.deepEqual(text, ['1', '23']);
  assert.equal(softKeyboard.value, '\u200b');
});

test('soft keyboard commits a new composition and handles Enter while composing', async () => {
  const { softKeyboard, text, keys } = setup();

  softKeyboard.dispatch('focus');
  softKeyboard.value = '\u200bhello';
  softKeyboard.dispatch('compositionstart');
  softKeyboard.dispatch('compositionend');
  await new Promise((resolve) => setTimeout(resolve, 5));

  assert.deepEqual(text, ['hello']);

  let prevented = false;
  softKeyboard.dispatch('beforeinput', {
    cancelable: true,
    preventDefault: () => { prevented = true; },
    isComposing: true,
    inputType: 'insertLineBreak',
  });
  assert.equal(prevented, true);
  assert.deepEqual(keys, ['Enter']);
});
