import assert from 'node:assert/strict';
import test from 'node:test';

import { getKeycode } from '../src/lib/keymap.ts';

test('media keys are not sent as keyboard usages', () => {
  for (const name of ['MediaPlayPause', 'BrowserSearch', 'LaunchApp2', 'Sleep', 'Wake']) {
    assert.equal(getKeycode(name), undefined, name);
  }
  assert.equal(getKeycode('AudioVolumeUp'), 0x80);
  assert.equal(getKeycode('Power'), 0x66);
});

test('the HID-only profile keyboard sends usages up to 0x65 only', async () => {
  const { isUnsendableKey, setKeyboardMaxUsage } = await import('../src/lib/keymap.ts');
  setKeyboardMaxUsage(0x65);
  try {
    assert.equal(getKeycode('ContextMenu'), 0x65);
    for (const name of ['Power', 'F13', 'AudioVolumeUp', 'Lang1']) {
      assert.equal(getKeycode(name), undefined, name);
      assert.equal(isUnsendableKey(name), true, name);
    }
    assert.equal(isUnsendableKey('MediaPlayPause'), false);
  } finally {
    setKeyboardMaxUsage(0xe7);
  }
  assert.equal(getKeycode('F13'), 0x68);
});
