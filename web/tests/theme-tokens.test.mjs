import assert from 'node:assert/strict';
import test from 'node:test';
import { theme } from 'antd';

import { antdTokenOverrides } from '../src/lib/theme-tokens.ts';

test("a token the style sheet lacks leaves antd's default in place", () => {
  const overrides = antdTokenOverrides({ success: '#15803d', radiusPanel: 8 });
  assert.deepEqual(overrides, { colorSuccess: '#15803d', borderRadiusLG: 8 });
  const design = theme.getDesignToken({ token: overrides });
  assert.equal(design.colorSuccess, '#15803d');
  assert.equal(design.colorError, '#ff4d4f');
  assert.equal(design.borderRadius, 6);
  assert.equal(design.borderRadiusLG, 8);
});
