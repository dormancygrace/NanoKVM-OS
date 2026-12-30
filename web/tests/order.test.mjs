import assert from 'node:assert/strict';
import test from 'node:test';

import { createOrder } from '../src/hooks/useOrder.ts';

test('an answer to an older question counts for nothing', () => {
  const order = createOrder();
  const first = order.ask();
  const second = order.ask();
  assert.equal(order.take(second), true);
  assert.equal(order.take(first), false);
  const before = order.ask();
  order.forget();
  assert.equal(order.take(before), false);
  assert.equal(order.take(order.ask()), true);
});
