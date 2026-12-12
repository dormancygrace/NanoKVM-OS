import { useSyncExternalStore } from 'react';

// The images this page serves to the computer from a file of this browser
// (From this computer). Each lives as long as its socket, and the socket as
// long as the part of the page that opened it: leaving that page inside the
// interface ends it with no warning from the browser, which warns only when
// the tab itself goes. What leads away asks first (BrowserImageGuard).
const sockets = new Set<WebSocket>();
const listeners = new Set<() => void>();
const changed = () => listeners.forEach((listener) => listener());

export function trackBrowserImage(socket: WebSocket) {
  sockets.add(socket);
  changed();
  socket.addEventListener('close', () => {
    sockets.delete(socket);
    changed();
  });
}

const subscribe = (listener: () => void) => {
  listeners.add(listener);
  return () => listeners.delete(listener);
};

// Whether an image is being served from this page.
export const useBrowserImages = () => useSyncExternalStore(subscribe, () => sockets.size > 0);
