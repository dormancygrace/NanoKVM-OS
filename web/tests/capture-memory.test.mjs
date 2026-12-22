import assert from 'node:assert/strict';
import test from 'node:test';

import { captureOff, readCaptureOff, rememberCapture } from '../src/lib/capture-memory.ts';

test('the capture is as it was the last time until the device answers', () => {
  assert.equal(captureOff(false, false, true), true);
  assert.equal(captureOff(true, true, true), false);
  assert.equal(captureOff(true, false, false), true);
});

test('the capture off is remembered (not without storage), on forgotten', (t) => {
  rememberCapture(false);
  assert.equal(readCaptureOff(), false);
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
