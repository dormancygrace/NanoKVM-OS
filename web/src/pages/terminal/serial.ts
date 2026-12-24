import { getRecheck } from '@/api/auth.ts';
import { notifyAuthExpired } from '@/lib/auth-events.ts';
import { requestRecheck } from '@/lib/recheck.ts';
import { getBaseUrl } from '@/lib/service.ts';

import type { ConsoleEngine } from './engine';
import { startHeartbeat } from './heartbeat.ts';
import { readSerialResume, storeSerialResume } from './launch.ts';

const retryDelays = [1000, 2000, 4000, 8000];

export function attachSerial(
  engine: ConsoleEngine,
  element: HTMLElement,
  query: string,
  wakeHost: boolean,
  text: { reconnecting: string; disconnected: string; takenOver: string },
  // the server would not open the port (another function has it, or it is gone)
  onRefused?: () => void
) {
  const { terminal } = engine;
  let socket: WebSocket | null = null;
  let heartbeat: ReturnType<typeof startHeartbeat> | undefined;
  let disposed = false;
  const left = new AbortController();
  let ready = false;
  let resizeNonce = '';
  let retryTimer = 0;
  let retries = 0;
  let onEnter: (() => void) | null = null;

  const notice = (message: string) => terminal.writeln(`\r\n\x1b[33m${message}\x1b[0m`);
  const send = (data: string | Uint8Array<ArrayBuffer>) => {
    if (ready && socket?.readyState === WebSocket.OPEN) socket.send(data);
  };
  const sendSize = () => {
    if (resizeNonce)
      send(`\x1b]777;nkos-size;1;${resizeNonce};${terminal.rows};${terminal.cols}\x07`);
  };
  const resizeProtocol = engine.onResizeRequest((data) => {
    const match = /^nkos-resize;1;([a-f0-9]{32})$/.exec(data);
    if (!match) return false;
    resizeNonce = match[1];
    sendSize();
    return true;
  });
  const resize = () => {
    engine.fit();
    sendSize();
  };

  const reconnect = async () => {
    window.clearTimeout(retryTimer);
    onEnter = null;
    const fresh = await getRecheck()
      .then((rsp) => (rsp.code === 0 ? rsp.data.fresh : null))
      .catch(() => null);
    if (disposed) return;
    if (fresh === null) return retry();
    if (!fresh && !(await requestRecheck('device', left.signal))) {
      if (!disposed) {
        notice(text.disconnected);
        onEnter = reconnect;
      }
      return;
    }
    if (!disposed) connect();
  };

  const retry = () => {
    onEnter = reconnect;
    retryTimer = window.setTimeout(
      reconnect,
      retryDelays[Math.min(retries, retryDelays.length - 1)]
    );
    retries += 1;
  };

  function connect() {
    const resume = readSerialResume();
    const address = `${getBaseUrl('ws')}/api/vm/terminal?${query}`;
    const ws = new WebSocket(
      resume ? `${address}&serialSession=${encodeURIComponent(resume)}` : address
    );
    socket = ws;
    ws.binaryType = 'arraybuffer';
    ws.onopen = () => {
      if (socket !== ws) return;
      // Older servers do not send an attach message.
      ready = !resume;
      if (ready && wakeHost) send('\r');
    };
    const disconnected = (code?: number, reason?: string) => {
      if (disposed || socket !== ws) return;
      ready = false;
      socket = null;
      heartbeat?.dispose();
      heartbeat = undefined;
      if (code === 4401) {
        storeSerialResume('');
        notifyAuthExpired();
      } else if (code === 4409) {
        notice(text.takenOver);
        onEnter = reconnect;
      } else if (code === 4411 || code === 1000) {
        storeSerialResume('');
        notice(text.disconnected);
        onEnter = reconnect;
        if (reason === 'serial terminal could not open') onRefused?.();
      } else {
        if (code === 4404) {
          storeSerialResume('');
          resizeNonce = '';
        }
        if (!retries) notice(text.reconnecting);
        retry();
      }
    };
    ws.onmessage = (event: MessageEvent<ArrayBuffer | string>) => {
      if (socket !== ws) return;
      if (typeof event.data !== 'string') {
        engine.write(new Uint8Array(event.data));
        return;
      }
      const control = JSON.parse(event.data) as {
        session?: string;
        heartbeat?: boolean;
        pong?: boolean;
      };
      if (control.pong) heartbeat?.pong();
      if (!control.session) return;
      storeSerialResume(control.session);
      ready = true;
      retries = 0;
      if (control.heartbeat) {
        heartbeat = startHeartbeat(ws, () => {
          if (socket !== ws) return;
          ws.close();
          disconnected();
        });
      }
      sendSize();
    };
    ws.onclose = (event) => disconnected(event.code, event.reason);
  }

  const input = engine.onData((data) => send(data));
  const binary = terminal.onBinary((data) =>
    send(Uint8Array.from(data, (c) => c.charCodeAt(0) & 0xff))
  );
  const enter = terminal.onKey(({ domEvent }) => {
    if (domEvent.key === 'Enter') onEnter?.();
  });
  const observer = new ResizeObserver(resize);
  observer.observe(element);
  window.addEventListener('resize', resize);
  connect();

  return {
    resize,
    dispose() {
      disposed = true;
      left.abort();
      window.clearTimeout(retryTimer);
      heartbeat?.dispose();
      socket?.close();
      socket = null;
      observer.disconnect();
      window.removeEventListener('resize', resize);
      input.dispose();
      binary.dispose();
      enter.dispose();
      resizeProtocol.dispose();
    }
  };
}
