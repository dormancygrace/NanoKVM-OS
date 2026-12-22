import assert from 'node:assert/strict';
import test from 'node:test';

import { captureOff, readCaptureOff, rememberCapture } from '../src/lib/capture-memory.ts';

test('until the device answers, the capture is as it was the last time', () => {
  assert.equal(captureOff(false, false, true), true);
  assert.equal(captureOff(false, false, false), false);
});

test('the answer of the device wins over what the page remembers', () => {
  assert.equal(captureOff(true, true, true), false);
  assert.equal(captureOff(true, false, false), true);
});

test('a browser without storage remembers nothing and does not fail', () => {
  rememberCapture(false);
  assert.equal(readCaptureOff(), false);
});

test('the capture switched off is remembered, switched on forgotten', (t) => {
  const kept = new Map();
  globalThis.localStorage = {
    getItem: (key) => kept.get(key) ?? null,
    setItem: (key, value) => kept.set(key, value),
    removeItem: (key) => kept.delete(key)
  };
  t.after(() => delete globalThis.localStorage);
  rememberCapture(false);
  assert.equal(readCaptureOff(), true);
  rememberCapture(true);
  assert.equal(readCaptureOff(), false);
});
