import assert from 'node:assert/strict';
import test from 'node:test';

import { DelayMeter, delayStages, webrtcDelay } from '../src/pages/desktop/screen/delay-meter.ts';

test('the time on the way comes from the most exact clock answer', () => {
  const meter = new DelayMeter(0);
  // The device's clock is 5000 ms ahead. The first answer is late on its way back.
  meter.answer(100, 5_105_000, 180);
  meter.answer(200, 5_202_000, 204);
  meter.received(5_300_000, 312); // left at 300, came at 312
  meter.decoded(5_300_000, 317);
  meter.shown(5_300_000, 320);
  const delay = meter.take(1000);
  assert.equal(delay.networkMs, 12);
  assert.equal(delay.decodeMs, 5);
  assert.equal(delay.displayMs, 3);
  assert.equal(delay.rttMs, 4);
  assert.equal(delay.fps, 1);
  // Nothing came since: no averages of old pictures.
  assert.equal(meter.take(2000).networkMs, null);
});

test('without a clock answer the network time is unknown, the rest is not', () => {
  const meter = new DelayMeter(0);
  meter.received(1000, 10);
  meter.decoded(1000, 14);
  const delay = meter.take(1000);
  assert.equal(delay.networkMs, null);
  assert.equal(delay.rttMs, null);
  assert.equal(delay.decodeMs, 4);
});

test('a new connection forgets the clock of the old one', () => {
  const meter = new DelayMeter(0);
  meter.answer(0, 9_000_000, 2);
  meter.reset();
  meter.received(1000, 10);
  assert.equal(meter.take(1000).networkMs, null);
});

test('WebRTC: half a round trip, and the loss of the last second', () => {
  const now = {
    decodeMs: 2,
    jitterBufferMs: 20,
    decodedFps: 60,
    rttMs: 8,
    packetsLost: 15,
    packetsReceived: 1095
  };
  const delay = webrtcDelay(now, { packetsLost: 10, packetsReceived: 1000 });
  assert.equal(delay.networkMs, 4);
  assert.equal(delay.displayMs, 20);
  assert.equal(delay.lossPercent, 5);
  assert.equal(webrtcDelay(now, null).lossPercent, null);
  assert.equal(webrtcDelay(now, { packetsLost: 16, packetsReceived: 1000 }).lossPercent, 0);
});

test('the total covers the known stages and names the slowest', () => {
  const viewer = {
    networkMs: 30,
    decodeMs: 4,
    displayMs: 1,
    fps: 60,
    rttMs: 5,
    lossPercent: null
  };
  const device = { active: true, captureMs: 5, encodeMs: 10, fps: 60, kbps: 8000 };
  const full = delayStages(device, viewer);
  assert.equal(full.totalMs, 50);
  assert.equal(full.slowest, 'network');
  assert.equal(full.complete, true);
  const part = delayStages({ active: true, encodeMs: 10, fps: 60, kbps: 8000 }, null);
  assert.equal(part.totalMs, 10);
  assert.equal(part.complete, false);
  assert.equal(delayStages(null, null).totalMs, null);
});
