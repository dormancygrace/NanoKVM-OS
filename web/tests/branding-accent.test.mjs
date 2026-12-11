import assert from 'node:assert/strict';
import test from 'node:test';

import { colorOnDark, colorOnLight } from '../src/jotai/branding.ts';

test('the accent stays legible on dark surfaces for a dark brand colour', () => {
  // Dark grey on a #1f1f1f dialog used to be invisible.
  assert.equal(colorOnDark('#1F1F1F'), '#8B8B8B');
  // A colour that already reads is kept, in both themes' directions.
  assert.equal(colorOnDark('#45E9A0'), '#45E9A0');
  assert.equal(colorOnLight('#1F1F1F'), '#1F1F1F');
});
