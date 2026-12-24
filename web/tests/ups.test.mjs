import assert from 'node:assert/strict';
import test from 'node:test';

import { upsBadges } from '../src/lib/ups.ts';

const shown = (status) =>
  upsBadges(status)
    .map(({ key, tone }) => `${key}:${tone}`)
    .join(' ');

test('a UPS says where its power comes from and all that wants attention', () => {
  assert.equal(shown('OL CHRG'), 'online:success');
  assert.equal(shown('OL CHRG LB'), 'online:success lowBattery:warning');
  assert.equal(shown('OL RB'), 'online:success replaceBattery:danger');
  assert.equal(shown('OL BYPASS OVER'), 'online:success bypass:warning overload:danger');
  assert.equal(shown('OB DISCHRG LB'), 'onBattery:warning lowBattery:danger');
  assert.equal(shown('CAL'), '');
  assert.equal(shown(undefined), '');
});
