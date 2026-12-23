import assert from 'node:assert/strict';
import test from 'node:test';

import { shownEncoderCodec } from '../src/lib/encoder.ts';
import { consoleVideoMode } from '../src/lib/video-mode.ts';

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
