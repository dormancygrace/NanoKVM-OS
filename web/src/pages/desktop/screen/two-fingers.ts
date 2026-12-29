// Tells what two fingers on the picture do: spread or pinch to enlarge it, or
// go the same way to scroll or to move it.
type Contact = { identifier: number; clientX: number; clientY: number };
type Point = { x: number; y: number };
export type TwoFingerStep = {
  kind: 'wait' | 'drag' | 'pinch';
  from: Point;
  to: Point;
  ratio: number;
};

// Sent on the console when a gesture belongs to the picture instead of the mouse.
export const viewGestureEvent = 'nanokvm:view-gesture';

// The same tolerance as in mouse/touch-chord.ts: less is still a tap.
const SLOP = 8;
// A drag turns into a pinch when the fingers clearly part after all.
const LATE_PINCH = 40;

const measure = ([a, b]: Contact[]) => ({
  x: (a.clientX + b.clientX) / 2,
  y: (a.clientY + b.clientY) / 2,
  spread: Math.max(1, Math.hypot(a.clientX - b.clientX, a.clientY - b.clientY))
});

export function createTwoFingers() {
  let ids: number[] = [];
  let kind: TwoFingerStep['kind'] = 'wait';
  let first = { x: 0, y: 0, spread: 1 };
  let last = first;
  // All the way the fingers went together, there and back.
  let travel = 0;
  return {
    start(points: Contact[]) {
      ids = points.length === 2 ? points.map((p) => p.identifier) : [];
      kind = 'wait';
      travel = 0;
      if (ids.length === 2) first = last = measure(points);
    },
    // What changed since the previous step, or null without two known fingers.
    move(points: Contact[]): TwoFingerStep | null {
      if (ids.length !== 2 || points.length !== 2) return null;
      const pair = ids.map((id) => points.find((p) => p.identifier === id));
      if (!pair[0] || !pair[1]) return null;
      const now = measure(pair as Contact[]);
      const apart = Math.abs(now.spread - first.spread);
      const moved = Math.hypot(now.x - first.x, now.y - first.y);
      // While waiting, last is still the starting point. Count that distance only once.
      if (kind === 'wait') travel = moved;
      else travel += Math.hypot(now.x - last.x, now.y - last.y);
      if (kind === 'wait' && Math.max(apart, moved) >= SLOP) {
        kind = apart > moved ? 'pinch' : 'drag';
      } else if (kind === 'drag' && apart >= LATE_PINCH && apart > travel) {
        kind = 'pinch';
        last = now;
      }
      const from = { x: last.x, y: last.y };
      const ratio = kind === 'pinch' ? now.spread / last.spread : 1;
      if (kind !== 'wait') last = now;
      return { kind, from, to: { x: now.x, y: now.y }, ratio };
    }
  };
}
