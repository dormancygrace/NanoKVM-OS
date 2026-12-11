import assert from 'node:assert/strict';
import test from 'node:test';

import { confirmFlow } from '../src/lib/confirm-flow.ts';

const pending = Symbol('pending');
const peek = (promise) => Promise.race([promise, Promise.resolve(pending)]);

test('delayed success: no dismissal and no answer while the action runs', async () => {
  const action = Promise.withResolvers();
  const locks = [];
  const flow = confirmFlow(
    () => action.promise,
    (locked) => locks.push(locked)
  );
  const ok = flow.ok();
  assert.equal(flow.cancel(), false);
  assert.equal(await peek(flow.result), pending);
  action.resolve();
  await ok;
  assert.equal(await flow.result, true);
  assert.deepEqual(locks, [true]);
});

test('reject, then cancel: the dialog is unlocked and the answer is false', async () => {
  const locks = [];
  const flow = confirmFlow(
    () => Promise.reject(new Error('refused')),
    (locked) => locks.push(locked)
  );
  await assert.rejects(flow.ok(), /refused/);
  assert.deepEqual(locks, [true, false]);
  assert.equal(await peek(flow.result), pending);
  assert.equal(flow.cancel(), true);
  assert.equal(await flow.result, false);
});

test('reject, then a retry that succeeds confirms', async () => {
  let attempt = 0;
  const run = async () => assert.notEqual(++attempt, 1, 'refused');
  const flow = confirmFlow(run, () => {});
  await assert.rejects(flow.ok(), /refused/);
  await flow.ok();
  assert.equal(await flow.result, true);
});
