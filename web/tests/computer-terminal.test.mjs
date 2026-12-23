import assert from 'node:assert/strict';
import { registerHooks } from 'node:module';
import test from 'node:test';

const sockets = [];
class Socket {
  static OPEN = 1;
  readyState = 0;
  sent = [];
  constructor() {
    sockets.push(this);
  }
  send(data) {
    this.sent.push(typeof data === 'string' ? data : new TextDecoder().decode(data));
  }
  open() {
    this.readyState = 1;
    this.onopen();
  }
  end(reason) {
    this.readyState = 3;
    this.onclose({ code: 4411, reason });
  }
  close() {}
}
globalThis.window = new EventTarget();
globalThis.WebSocket = Socket;
globalThis.ResizeObserver = class {
  observe() {}
  disconnect() {}
};
// The server's address and answers: these modules need Vite and a browser.
const stubs = {
  '@/api/auth.ts':
    'export const getRecheck = async () => ({ code: 0, data: { fresh: true, totp: false } });',
  '@/lib/service.ts': "export const getBaseUrl = () => 'ws://kvm';"
};
registerHooks({
  resolve: (specifier, context, next) =>
    stubs[specifier]
      ? {
          url: `data:text/javascript,${encodeURIComponent(stubs[specifier])}`,
          format: 'module',
          shortCircuit: true
        }
      : next(specifier, context)
});
const { attachComputer } = await import('../src/pages/terminal/computer.ts');

// A terminal as both engines drive it: the key first, then its text.
function open() {
  const listeners = {};
  const on = (name) => (listener) => {
    listeners[name] = listener;
    return { dispose() {} };
  };
  const engine = {
    terminal: {
      rows: 24,
      cols: 80,
      reset() {},
      writeln() {},
      onKey: on('key'),
      onBinary: on('binary')
    },
    fit() {},
    write() {},
    onData: on('data')
  };
  const session = attachComputer(engine, {}, {});
  const press = (key) => {
    listeners.key({ domEvent: { key } });
    listeners.data(key === 'Enter' ? '\r' : key);
  };
  return { session, press };
}
const size = '{"rows":24,"cols":80}';
const settled = () => new Promise((resolve) => setTimeout(resolve));

test('what is typed before the terminal is open is sent after its size', () => {
  const { session, press } = open();
  const socket = sockets.at(-1);
  press('l');
  press('s');
  assert.deepEqual(socket.sent, []);
  socket.open();
  press('Enter');
  assert.deepEqual(socket.sent, [size, 'l', 's', '\r']);
  session.dispose();
});

test('Enter opens a new terminal: what follows it is kept, the Enter is not', async () => {
  const { session, press } = open();
  sockets.at(-1).open();
  sockets.at(-1).end('exited');
  press('x');
  const before = sockets.length;
  press('Enter');
  await Promise.resolve();
  press('d');
  await settled();
  assert.equal(sockets.length, before + 1);
  press('i');
  sockets.at(-1).open();
  press('r');
  assert.deepEqual(sockets.at(-1).sent, [size, 'd', 'i', 'r']);
  session.dispose();
});

test('what was typed for a terminal that did not open is dropped', async () => {
  const { session, press } = open();
  press('x');
  sockets.at(-1).end('busy');
  press('Enter');
  await settled();
  sockets.at(-1).open();
  assert.deepEqual(sockets.at(-1).sent, [size]);
  session.dispose();
});
