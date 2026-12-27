import test from 'node:test';
import assert from 'node:assert/strict';
import { markTitle, parseIdentity, windowTitle } from '../web/window-identity.js';

test('the name and icon from the Hub are read from the fragment', () => {
  const fragment = new URLSearchParams({ name: 'Büro & PC #1', icon: 'iVBORw0+/A==' }).toString();
  assert.deepEqual(parseIdentity(`#${fragment}`), {
    name: 'Büro & PC #1',
    icon: 'data:image/png;base64,iVBORw0+/A==',
  });
});

test('anything else in the fragment is ignored', () => {
  assert.deepEqual(parseIdentity(''), { name: '', icon: '' });
  assert.deepEqual(parseIdentity(null), { name: '', icon: '' });
  assert.equal(parseIdentity('#icon=https://example.com/a.png').icon, '');
  assert.equal(parseIdentity('#icon=data:text/html,x').icon, '');
  assert.equal(parseIdentity(`#icon=${'A'.repeat(50000)}`).icon, '');
  assert.equal(parseIdentity('#name=a%0Ab').name, 'a b');
  assert.equal(parseIdentity(`#name=${'x'.repeat(500)}`).name.length, 80);
});

test('the title names the device first', () => {
  assert.equal(windowTitle({ name: 'Gaming' }, 'DESKTOP-1'), 'Gaming · TailRemote');
  assert.equal(windowTitle({ name: '' }, 'DESKTOP-1', 'Display 2'), 'DESKTOP-1 · Display 2 · TailRemote');
});

test('the title carries one invisible mark while the viewer wants the shortcuts', () => {
  const marked = markTitle('Gaming · TailRemote', true);
  assert.equal(marked, 'Gaming · TailRemote\u200b');
  assert.equal(markTitle(marked, true), marked);
  assert.equal(markTitle(marked, false), 'Gaming · TailRemote');
});
