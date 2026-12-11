const pingPeriod = 3000;
const pongTimeout = 10000;
const ping = new Blob(['{"ping":true}'], { type: 'application/json' });

// The WebSocket's transport pong only proves the browser's network stack is
// alive. This pong is produced by the terminal handler and observed by the page.
export function startHeartbeat(socket: WebSocket, lost: () => void) {
  let timeout = window.setTimeout(lost, pongTimeout);
  const interval = window.setInterval(() => {
    if (socket.readyState === WebSocket.OPEN && socket.bufferedAmount === 0) socket.send(ping);
  }, pingPeriod);
  return {
    pong() {
      window.clearTimeout(timeout);
      timeout = window.setTimeout(lost, pongTimeout);
    },
    dispose() {
      window.clearInterval(interval);
      window.clearTimeout(timeout);
    }
  };
}
