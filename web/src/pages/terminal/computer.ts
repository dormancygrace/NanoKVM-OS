import { getRecheck } from '@/api/auth.ts';
import { notifyAuthExpired } from '@/lib/auth-events.ts';
import { requestRecheck } from '@/lib/recheck.ts';
import { getBaseUrl } from '@/lib/service.ts';

import type { ConsoleEngine } from './engine';

export type ComputerText = {
  ended: string;
  lost: string;
  busy: string;
  unavailable: string;
  failed: string;
  declined: string;
};

// Close codes of server-cpp: a revoked session, and the end of the terminal
// with its reason (src/usb/agent.cpp).
const sessionRevoked = 4401;
const terminalEnded = 4411;

// attachComputer connects the terminal to a shell the agent starts on the
// computer. The shell ends with the connection, so a new connection is a new
// shell, and only Enter starts one.
export function attachComputer(engine: ConsoleEngine, element: HTMLElement, text: ComputerText) {
  const { terminal } = engine;
  let ws: WebSocket | null = null;
  let disposed = false;
  let waiting = false;
  // What is typed while a terminal is being opened: it is sent once it is
  // open. null when none is being opened.
  let typed: Uint8Array<ArrayBuffer>[] | null = null;
  const left = new AbortController();

  const notice = (message: string) => {
    terminal.writeln(`\r\n\x1b[33m${message}\x1b[0m`);
    waiting = true;
    typed = null;
  };
  const send = (data: string | Uint8Array<ArrayBuffer>) => {
    if (ws?.readyState === WebSocket.OPEN) ws.send(data);
  };
  // Text is the size of the terminal, bytes are what was typed.
  const sendSize = () => send(JSON.stringify({ rows: terminal.rows, cols: terminal.cols }));
  const type = (data: Uint8Array<ArrayBuffer>) => {
    if (typed) typed.push(data);
    else send(data);
  };

  const connect = () => {
    waiting = false;
    typed ??= [];
    const socket = new WebSocket(`${getBaseUrl('ws')}/api/vm/computer-agent/terminal`);
    socket.binaryType = 'arraybuffer';
    ws = socket;
    socket.onopen = () => {
      if (disposed) return socket.close();
      sendSize();
      typed?.forEach(send);
      typed = null;
    };
    socket.onmessage = (event: MessageEvent<ArrayBuffer | string>) => {
      if (ws === socket && typeof event.data !== 'string') engine.write(new Uint8Array(event.data));
    };
    socket.onclose = ({ code, reason }) => {
      if (disposed || ws !== socket) return;
      ws = null;
      if (code === sessionRevoked) notifyAuthExpired();
      else if (code !== terminalEnded) notice(text.lost);
      else if (reason === 'exited' || reason === 'closed') notice(text.ended);
      else if (reason === 'busy') notice(text.busy);
      else if (reason === 'unavailable' || reason === 'unsupported') notice(text.unavailable);
      else notice(reason === 'lost' ? text.lost : text.failed);
    };
  };

  // The server opens a terminal only within a few minutes of a password
  // confirmation, so confirm first, as the page did when it opened.
  const reconnect = async () => {
    waiting = false;
    // from the next key on: this Enter is not for the new shell
    queueMicrotask(() => (typed = []));
    const fresh = await getRecheck()
      .then((rsp) => (rsp.code === 0 ? rsp.data.fresh : null))
      .catch(() => null);
    if (disposed) return;
    if (fresh === null) return notice(text.lost);
    if (!fresh && !(await requestRecheck('computer', left.signal))) {
      if (!disposed) notice(text.declined);
      return;
    }
    if (disposed) return;
    terminal.reset();
    connect();
  };

  const encoder = new TextEncoder();
  const input = engine.onData((data) => type(encoder.encode(data)));
  const mouse = terminal.onBinary((data) =>
    type(Uint8Array.from(data, (c) => c.charCodeAt(0) & 0xff))
  );
  const enter = terminal.onKey(({ domEvent }) => {
    if (domEvent.key === 'Enter' && waiting) void reconnect();
  });
  const resize = () => {
    engine.fit();
    sendSize();
  };
  const observer = new ResizeObserver(resize);
  observer.observe(element);
  window.addEventListener('resize', resize, false);

  connect();

  return {
    resize,
    dispose() {
      disposed = true;
      left.abort();
      observer.disconnect();
      window.removeEventListener('resize', resize, false);
      input.dispose();
      mouse.dispose();
      enter.dispose();
      ws?.close();
      ws = null;
    }
  };
}
