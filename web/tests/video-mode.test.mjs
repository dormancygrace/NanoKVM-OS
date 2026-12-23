import assert from 'node:assert/strict';
import test from 'node:test';

import { shownEncoderCodec } from '../src/lib/encoder.ts';
import { consoleVideoMode } from '../src/lib/video-mode.ts';
import { followSaved } from '../src/lib/video-model.ts';

test('before the console opens, the mode and codec are those of the device', (t) => {
  let own = null;
  globalThis.localStorage = { getItem: () => own };
  globalThis.window = { isSecureContext: true, VideoDecoder: {}, RTCPeerConnection: {} };
  t.after(() => {
    delete globalThis.localStorage;
    delete globalThis.window;
  });
  assert.equal(consoleVideoMode('webrtc', true), 'h264');
  assert.equal(consoleVideoMode(undefined, true), 'direct');
  own = 'mjpeg';
  assert.equal(consoleVideoMode('webrtc', true), 'h264');
  assert.equal(consoleVideoMode('webrtc', false), 'mjpeg');
  own = 'h264';
  assert.equal(shownEncoderCodec('h265'), 'h265');
  assert.equal(shownEncoderCodec(''), 'h264');
});

test('an untouched form follows the device, an edit stays and takes nothing else along', () => {
  const before = { codec: 'h265', fps: 60 };
  const saved = { codec: 'h264', fps: 60 };
  assert.deepEqual(followSaved(before, before, saved), saved);
  assert.deepEqual(followSaved({ ...before, fps: 30 }, before, saved), { codec: 'h264', fps: 30 });
});
