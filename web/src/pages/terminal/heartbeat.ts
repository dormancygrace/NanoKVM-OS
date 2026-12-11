const pingPeriod = 3000;
const pongTimeout = 10000;
const ping = new Blob(['{"ping":true}'], { type: 'application/json' });

// The WebSocket's transport pong only proves the browser's network stack is
// alive. This pong is produced by the terminal handler and observed by the page.
export function startHeartbeat(socket: WebSocket, lost: () => void) {
  let timeout: number | undefined;
  const probe = () => {
    if (timeout !== undefined || socket.readyState !== WebSocket.OPEN) return;
    // Queue at most one probe, even when a paste is still being sent.
    socket.send(ping);
    const sent = Date.now();
    timeout = window.setTimeout(() => {
      timeout = undefined;
      // Timers and incoming messages can both be suspended in a background
      // tab. Give the socket a fresh probe if this timer itself ran late.
      if (Date.now() - sent >= pongTimeout + pingPeriod) probe();
      else lost();
    }, pongTimeout);
  };
  const interval = window.setInterval(probe, pingPeriod);
  return {
    pong() {
      window.clearTimeout(timeout);
      timeout = undefined;
    },
    dispose() {
      window.clearInterval(interval);
      window.clearTimeout(timeout);
    }
  };
}
