import assert from 'node:assert/strict';
import test from 'node:test';

const page = new EventTarget();
globalThis.window = page;
const { RECHECK_ABANDONED_EVENT, RECHECK_EVENT, requestRecheck } =
  await import('../src/lib/recheck.ts');

// The dialog: its questions, and how often it was closed because nobody waits.
const questions = [];
let abandoned = 0;
page.addEventListener(RECHECK_EVENT, (event) => questions.push(event.detail));
page.addEventListener(RECHECK_ABANDONED_EVENT, () => {
  abandoned++;
  questions.at(-1).resolve(false);
});

test('leaving the page closes the question, and the next one is asked anew', async () => {
  const left = new AbortController();
  const answer = requestRecheck('computer', left.signal);
  assert.equal(questions.length, 1);
  left.abort();
  const next = requestRecheck('device');
  assert.equal(abandoned, 1);
  assert.equal(await answer, false);
  assert.deepEqual(
    questions.map(({ target }) => target),
    ['computer', 'device']
  );
  questions.at(-1).resolve(true);
  assert.equal(await next, true);
});

test('the question stays while somebody else waits for it', async () => {
  const before = abandoned;
  const left = new AbortController();
  const page = requestRecheck('device', left.signal);
  const action = requestRecheck();
  left.abort();
  assert.equal(abandoned, before);
  questions.at(-1).resolve(true);
  assert.equal(await action, true);
  await page;
});

test('a page that is left after the answer or before the question asks nothing', async () => {
  const before = [questions.length + 1, abandoned];
  const left = new AbortController();
  const answer = requestRecheck('device', left.signal);
  questions.at(-1).resolve(true);
  assert.equal(await answer, true);
  left.abort();
  assert.equal(await requestRecheck('device', left.signal), false);
  assert.deepEqual([questions.length, abandoned], before);
});
