import assert from 'node:assert/strict';
import test from 'node:test';

import { resolveVideoSmoothing } from '../src/lib/video-smoothing.ts';
import { computeDownscaleSize } from '../src/pages/desktop/screen/downscaler.ts';

test('resolveVideoSmoothing picks WebGL, then Canvas 2D, then off by default', () => {
  assert.equal(resolveVideoSmoothing(null, { webgl: true, canvas: true }), 'webgl');
  assert.equal(resolveVideoSmoothing(null, { webgl: false, canvas: true }), 'canvas');
  assert.equal(resolveVideoSmoothing(null, { webgl: false, canvas: false }), 'off');
  assert.equal(resolveVideoSmoothing('webgl', { webgl: false, canvas: true }), 'canvas');
  assert.equal(resolveVideoSmoothing('canvas', { webgl: true, canvas: true }), 'canvas');
  assert.equal(resolveVideoSmoothing('canvas', { webgl: true, canvas: false }), 'off');
  assert.equal(resolveVideoSmoothing('off', { webgl: true, canvas: true }), 'off');
});

test('computeDownscaleSize fits inside display bounds without upscaling', () => {
  assert.deepEqual(computeDownscaleSize(1920, 1080, 960, 540), { width: 960, height: 540 });
  assert.deepEqual(computeDownscaleSize(1920, 1080, 1280, 540), { width: 960, height: 540 });
  assert.deepEqual(computeDownscaleSize(1920, 1080, 2560, 1440), { width: 1920, height: 1080 });
  assert.deepEqual(computeDownscaleSize(1920, 1080, 0, 0), { width: 1920, height: 1080 });
});
