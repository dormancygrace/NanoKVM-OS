import assert from 'node:assert/strict';
import test from 'node:test';

import { readWhileVisible } from '../src/lib/visible-poll.ts';

test('reads at once when shown again, one read at a time', async () => {
  let visible = true;
  let tick, shown;
  const env = {
    isVisible: () => visible,
    onVisibilityChange: (callback) => ((shown = callback), () => {}),
    setInterval: (callback) => ((tick = callback), () => {})
  };
  let reads = 0;
  let answer;
  const stop = readWhileVisible(
    () => (reads++, new Promise((resolve) => (answer = resolve))),
    1,
    env
  );
  assert.equal(reads, 1);
  tick();
  assert.equal(reads, 1, 'the first is not answered yet');
  answer();
  await new Promise(setImmediate);
  visible = false;
  tick();
  assert.equal(reads, 1, 'a hidden page does not read');
  visible = true;
  shown();
  assert.equal(reads, 2);
  answer();
  await new Promise(setImmediate);
  stop();
  tick();
  assert.equal(reads, 2);
});
