import assert from 'node:assert/strict';
import test from 'node:test';

import { confirmFlow } from '../src/lib/confirm-flow.ts';

// A promise with its handles, and a way to see whether another has settled.
function deferred() {
  let resolve, reject;
  const promise = new Promise((res, rej) => {
    resolve = res;
    reject = rej;
  });
  return { promise, resolve, reject };
}
const pendingMark = Symbol('pending');
const peek = (promise) => Promise.race([promise, Promise.resolve(pendingMark)]);
const tick = () => new Promise((resolve) => setImmediate(resolve));

test('without an action, OK confirms and Cancel declines', async () => {
  const confirmed = confirmFlow(undefined, () => {});
  await confirmed.ok();
  assert.equal(await confirmed.result, true);

  const declined = confirmFlow(undefined, () => {});
  assert.equal(declined.cancel(), true);
  assert.equal(await declined.result, false);
});

test('delayed success: no dismissal and no answer while the action runs', async () => {
  const action = deferred();
  const locks = [];
  const flow = confirmFlow(
    () => action.promise,
    (locked) => locks.push(locked)
  );
  const ok = flow.ok();
  await tick();
  assert.deepEqual(locks, [true]);
  // Cancel and Escape arrive while the request is on its way.
  assert.equal(flow.cancel(), false);
  assert.equal(await peek(flow.result), pendingMark);

  action.resolve();
  await ok;
  assert.equal(await flow.result, true);
  assert.deepEqual(locks, [true]);
  // A late cancel does not change the answer.
  flow.cancel();
  assert.equal(await flow.result, true);
});

test('reject, then cancel: the dialog is unlocked and the answer is false', async () => {
  const action = deferred();
  const locks = [];
  const flow = confirmFlow(
    () => action.promise,
    (locked) => locks.push(locked)
  );
  const ok = flow.ok();
  await tick();
  action.reject(new Error('refused'));
  await assert.rejects(ok, /refused/);
  assert.deepEqual(locks, [true, false]);
  assert.equal(await peek(flow.result), pendingMark);

  assert.equal(flow.cancel(), true);
  assert.equal(await flow.result, false);
});

test('reject, then a second OK that succeeds confirms', async () => {
  let attempt = 0;
  const flow = confirmFlow(
    async () => {
      if (++attempt === 1) throw new Error('refused');
    },
    () => {}
  );
  await assert.rejects(flow.ok(), /refused/);
  await flow.ok();
  assert.equal(await flow.result, true);
  assert.equal(attempt, 2);
});

test('a second OK while the action runs does not start it again', async () => {
  const action = deferred();
  let started = 0;
  const flow = confirmFlow(
    () => {
      started++;
      return action.promise;
    },
    () => {}
  );
  const first = flow.ok();
  await flow.ok();
  action.resolve();
  await first;
  assert.equal(started, 1);
  assert.equal(await flow.result, true);
});
