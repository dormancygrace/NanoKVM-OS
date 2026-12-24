import assert from 'node:assert/strict';
import test from 'node:test';

import { clipboardBytes } from '../src/lib/computer-agent.ts';
import { sendFiles } from '../src/lib/computer-files.ts';

const settle = () => new Promise((resolve) => setTimeout(resolve, 5));

function start(files) {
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
    (state) => states.push(state)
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

test('clipboard text is measured in bytes', () => {
  assert.equal(clipboardBytes('жx'), 3);
});
