import assert from 'node:assert/strict';
import test from 'node:test';

import { computeDownscaleSize } from '../src/pages/desktop/screen/display-size.ts';
import { mapMediaRectToBacking } from '../src/pages/desktop/screen/geometry.ts';
import { candidates, readSettings } from '../src/pages/desktop/screen/render-policy.ts';

test('renderer preference, migration and bounded fallback by source', () => {
  for (const [source, mode, quality, legacy, expected] of [
    ['video', null, null, null, ['native']],
    ['direct', null, null, 'off', ['canvas']],
    ['tiles', null, null, 'webgl', ['webgl', 'canvas']],
    ['video', 'auto', 'high', 'off', ['webgpu', 'webgl', 'canvas', 'native']],
    ['direct', 'native', 'high', null, ['webgpu', 'webgl', 'canvas']],
    ['video', 'broken', 'invalid', 'webgl', ['native']],
    ['image', 'webgpu', 'high', null, ['native']],
    ['direct', 'webgpu', 'standard', null, ['webgpu', 'webgl', 'canvas']]
  ])
    assert.deepEqual(candidates(source, readSettings(mode, quality, legacy)), expected);
});

test('physical display fit and magnifier keep the last source pixel in bounds', () => {
  for (const [w, h, width, height] of [
    [0, 0, 1920, 1080],
    [3840, 2160, 1920, 1080],
    [863, 583, 863, 485],
    [300, 900, 300, 169],
    [1, 1, 1, 1]
  ]) {
    const target = computeDownscaleSize(1920, 1080, w, h);
    assert.deepEqual(target, { width, height });
    const r = mapMediaRectToBacking(
      { left: 1919, top: 1079, width: 1, height: 1 },
      { width: 1920, height: 1080 },
      target
    );
    assert.ok(
      Math.abs(r.left + r.width - width) < 1e-9 && Math.abs(r.top + r.height - height) < 1e-9
    );
  }
});
