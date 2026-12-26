import assert from 'node:assert/strict';
import test from 'node:test';

import { clipboardBytes } from '../src/lib/computer-agent.ts';
import { sameFiles, sendFiles } from '../src/lib/computer-files.ts';

const settle = () => new Promise((resolve) => setTimeout(resolve, 5));

function start(files, options) {
  const socket = {
    sent: [],
    closed: 0,
    send: (data) => socket.sent.push(data),
    close: () => socket.closed++
  };
  const states = [];
  const cancel = sendFiles(
    files,
    () => socket,
    (state) => states.push(state),
    options
  );
  return {
    socket,
    cancel,
    last: () => states.at(-1),
    say: (message) => socket.onmessage({ data: JSON.stringify(message) }),
    data: (index) =>
      Buffer.concat(
        socket.sent
          .filter((m) => typeof m !== 'string' && new DataView(m).getUint32(0, true) === index)
          .map((m) => Buffer.from(m).subarray(4))
      )
  };
}

test('files go out only as far as the computer allows', async () => {
  const big = Buffer.alloc(200_000, 7);
  const { socket, say, data, last } = start([
    new File(['hello'], 'a.txt'),
    new File([big], 'b.bin'),
    new File([], 'empty')
  ]);
  socket.onopen();
  assert.deepEqual(JSON.parse(socket.sent[0]), {
    files: [
      { name: 'a.txt', size: 5 },
      { name: 'b.bin', size: 200_000 },
      { name: 'empty', size: 0 }
    ]
  });
  await settle();
  assert.equal(socket.sent.length, 1);
  say({ type: 'credit', file: 1, bytes: 100_000 });
  say({ type: 'credit', file: 0, bytes: 100_000 });
  await settle();
  assert.equal(data(0).toString(), 'hello');
  assert.equal(data(1).length, 100_000);
  say({ type: 'credit', file: 1, bytes: 30_000 });
  say({ type: 'credit', file: 1, bytes: 100_000 });
  await settle();
  assert.ok(data(1).equals(big));
  assert.ok(socket.sent.slice(1).every((message) => message.byteLength <= 64 * 1024 + 4));
  for (const file of [0, 1, 2]) {
    assert.equal(last().ended, false);
    say({ type: 'done', file, status: 'ok', path: `/home/${file}` });
  }
  assert.equal(last().ended, true);
  assert.equal(last().error, '');
  assert.deepEqual(
    last().files.map(({ state, path }) => [state, path]),
    [
      ['ok', '/home/0'],
      ['ok', '/home/1'],
      ['ok', '/home/2']
    ]
  );
});

test('a transfer that ends early keeps what arrived', async () => {
  const lost = start([new File(['1'], 'a'), new File(['2'], 'b')]);
  lost.socket.onopen();
  lost.say({ type: 'done', file: 0, status: 'ok', path: '/a' });
  lost.socket.onclose({ reason: '' });
  assert.deepEqual(
    lost.last().files.map((file) => file.state),
    ['ok', 'failed']
  );
  assert.equal(lost.last().error, 'lost');

  const refused = start([new File(['1'], 'a')]);
  refused.socket.onclose({ reason: 'unavailable' });
  assert.equal(refused.last().error, 'unavailable');

  const cancelled = start([new File(['1'], 'a')]);
  cancelled.socket.onopen();
  cancelled.cancel();
  assert.equal(cancelled.last().files[0].state, 'cancelled');
  assert.equal(cancelled.socket.closed, 1);
  cancelled.say({ type: 'credit', file: 0, bytes: 10 });
  cancelled.socket.onclose({ reason: '' });
  await settle();
  assert.equal(cancelled.data(0).length, 0);
  assert.equal(cancelled.last().error, '');

  const unreadable = start([
    {
      name: 'folder',
      size: 4096,
      slice: () => ({ arrayBuffer: () => Promise.reject(new Error()) })
    }
  ]);
  unreadable.socket.onopen();
  unreadable.say({ type: 'credit', file: 0, bytes: 5000 });
  await settle();
  assert.equal(unreadable.last().error, 'unreadable');
  assert.equal(unreadable.last().files[0].state, 'failed');
});

test('a transfer with a key goes on after a break', async (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const tick = async () => {
    for (let i = 0; i < 20; i++) await Promise.resolve();
    await new Promise((resolve) => setImmediate(resolve));
  };
  const big = Buffer.from(Array.from({ length: 100_000 }, (_, i) => i % 251));
  const { socket, say, data, last } = start([new File(['one'], 'a'), new File([big], 'b')], {
    key: '0123abcd',
    target: 'files',
    since: () => 40
  });
  const list = {
    files: [
      { name: 'a', size: 3 },
      { name: 'b', size: 100_000 }
    ],
    key: '0123abcd',
    target: 'files',
    since: 40
  };
  socket.onopen();
  assert.deepEqual(JSON.parse(socket.sent[0]), list);
  say({ type: 'credit', file: 0, bytes: 1000 });
  say({ type: 'done', file: 0, status: 'ok', path: '/a' });
  say({ type: 'credit', file: 1, bytes: 30_000 });
  await tick();
  assert.equal(data(1).length, 30_000);
  socket.onclose({ reason: 'lost' });
  assert.equal(last().waiting, true);
  assert.equal(last().ended, false);

  // The computer has 20 000 bytes of the second file, and all of the first.
  socket.sent.length = 0;
  t.mock.timers.tick(3000);
  socket.onopen();
  assert.deepEqual(JSON.parse(socket.sent[0]), list);
  say({ type: 'resume', file: 0, sent: 3 });
  say({ type: 'done', file: 0, status: 'ok', path: '/a' });
  say({ type: 'resume', file: 1, sent: 20_000 });
  say({ type: 'credit', file: 1, bytes: 90_000 });
  await tick();
  await tick();
  assert.equal(last().waiting, false);
  assert.ok(data(1).equals(big.subarray(20_000)));
  say({ type: 'done', file: 1, status: 'ok', path: '/b' });
  assert.equal(last().ended, false, 'not in the clipboard yet');
  say({ type: 'placed', status: 'ok' });
  assert.equal(last().ended, true);
  assert.equal(last().placed, 'ok');
  assert.equal(last().error, '');
});

test('the page is told why nothing is put into its clipboard', () => {
  const options = { key: '0123abcd', target: 'files' };
  const full = start([new File(['1'], 'a')], options);
  full.socket.onopen();
  full.say({ type: 'placed', status: 'space' });
  assert.equal(full.last().error, 'space');
  assert.equal(full.last().files[0].state, 'failed');

  const kept = start([new File(['1'], 'a')], options);
  kept.socket.onopen();
  kept.say({ type: 'placed', status: 'kept' });
  assert.deepEqual([kept.last().error, kept.last().files[0].state], ['', 'cancelled']);

  const cancelled = start([new File(['1'], 'a')], options);
  cancelled.socket.onopen();
  cancelled.say({ type: 'credit', file: 0, bytes: 0 });
  cancelled.cancel();
  assert.deepEqual(JSON.parse(cancelled.socket.sent.at(-1)), { cancel: true });
  assert.equal(cancelled.last().files[0].state, 'cancelled');
});

test('files are the same only with the same content', async () => {
  const file = (content, name = 'a.txt') => new File([content], name, { lastModified: 5 });
  assert.equal(await sameFiles([file('AAAA')], [file('AAAA')]), true);
  assert.equal(await sameFiles([file('AAAA')], [file('BBBB')]), false);
  // A length that is not a whole number of words, and a difference in its rest.
  assert.equal(await sameFiles([file('AAAAB')], [file('AAAAB')]), true);
  assert.equal(await sameFiles([file('AAAAB')], [file('AAAAC')]), false);
  assert.equal(await sameFiles([file('AAAA')], [file('AAAA', 'b.txt')]), false);
  assert.equal(await sameFiles([file('AAAA')], [file('AAAA'), file('AAAA')]), false);
  const gone = Object.assign(file('AAAA'), {
    slice: () => ({ arrayBuffer: () => Promise.reject(new Error('changed on the disk')) })
  });
  assert.equal(await sameFiles([gone], [file('AAAA')]), false);
});

test('clipboard text is measured in bytes', () => {
  assert.equal(clipboardBytes('жx'), 3);
});
