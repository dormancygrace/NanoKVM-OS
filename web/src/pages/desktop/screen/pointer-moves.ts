// The relative mouse tells the enlarged picture how far it was sent, so that
// the picture can follow the pointer.
type Listener = (deltaX: number, deltaY: number) => void;

const listeners = new Set<Listener>();

export function onPointerMove(listener: Listener) {
  listeners.add(listener);
  return () => {
    listeners.delete(listener);
  };
}

// One report carries at most 127 steps (lib/mouse.ts).
const step = (delta: number) => Math.min(127, Math.max(-127, Math.round(delta)));

export function reportPointerMove(deltaX: number, deltaY: number) {
  listeners.forEach((listener) => listener(step(deltaX), step(deltaY)));
}
