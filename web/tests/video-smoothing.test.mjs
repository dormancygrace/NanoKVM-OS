import assert from 'node:assert/strict';
import test from 'node:test';

import {
  isSoftwareWebGLRenderer,
  nextSmoothingFallback,
  resolveVideoSmoothing
} from '../src/lib/video-smoothing.ts';
import { computeDownscaleSize } from '../src/pages/desktop/screen/downscaler.ts';
import { mapMediaRectToBacking } from '../src/pages/desktop/screen/geometry.ts';

test('resolveVideoSmoothing picks WebGL, then Canvas 2D, then off by default', () => {
  assert.equal(resolveVideoSmoothing(null, { webgl: true, canvas: true }), 'webgl');
  assert.equal(resolveVideoSmoothing(null, { webgl: false, canvas: true }), 'canvas');
  assert.equal(resolveVideoSmoothing(null, { webgl: false, canvas: false }), 'off');
  assert.equal(resolveVideoSmoothing('webgl', { webgl: false, canvas: true }), 'canvas');
  assert.equal(resolveVideoSmoothing('canvas', { webgl: true, canvas: true }), 'canvas');
  assert.equal(resolveVideoSmoothing('canvas', { webgl: true, canvas: false }), 'off');
  assert.equal(resolveVideoSmoothing('off', { webgl: true, canvas: true }), 'off');
});

test('nextSmoothingFallback and software WebGL detection downgrade cleanly', () => {
  assert.equal(nextSmoothingFallback('webgl', { webgl: false, canvas: true }), 'canvas');
  assert.equal(nextSmoothingFallback('webgl', { webgl: false, canvas: false }), 'off');
  assert.equal(nextSmoothingFallback('canvas', { webgl: false, canvas: false }), 'off');
  assert.equal(isSoftwareWebGLRenderer('ANGLE (Google, Vulkan 1.3.0 (SwiftShader Device))'), true);
  assert.equal(isSoftwareWebGLRenderer('llvmpipe (LLVM 19.1.0, 256 bits)'), true);
  assert.equal(isSoftwareWebGLRenderer('ANGLE (Intel, Mesa Intel(R) Iris(R) Xe Graphics)'), false);
});

test('computeDownscaleSize fits inside display bounds without upscaling', () => {
  assert.deepEqual(computeDownscaleSize(1920, 1080, 960, 540), { width: 960, height: 540 });
  assert.deepEqual(computeDownscaleSize(1920, 1080, 1280, 540), { width: 960, height: 540 });
  assert.deepEqual(computeDownscaleSize(1920, 1080, 2560, 1440), { width: 1920, height: 1080 });
  assert.deepEqual(computeDownscaleSize(1920, 1080, 0, 0), { width: 1920, height: 1080 });
});

test('mapMediaRectToBacking maps full-res coordinates onto downscaled backing canvases', () => {
  // Right edge of 1920x1080 sampled from a 960x540 backing canvas stays inside bounds.
  assert.deepEqual(
    mapMediaRectToBacking(
      { left: 1860, top: 1020, width: 60, height: 60 },
      { width: 1920, height: 1080 },
      { width: 960, height: 540 }
    ),
    { left: 930, top: 510, width: 30, height: 30 }
  );
  // Full-resolution source (WebRTC <video> or tiled MJPEG offscreen canvas) is identity.
  assert.deepEqual(
    mapMediaRectToBacking(
      { left: 1860, top: 1020, width: 60, height: 60 },
      { width: 1920, height: 1080 },
      { width: 1920, height: 1080 }
    ),
    { left: 1860, top: 1020, width: 60, height: 60 }
  );
});
