// Where the computer's pointer is, in relative mode. The mouse only sends how
// far to go and the computer accelerates that as it likes, so its pointer is
// looked for in the picture: between two frames it disappears in one place and
// appears in another, in the direction that was sent. Between two finds, and
// where none is possible (a film, a game), the sent movement is added up.
export type Point = { x: number; y: number };
type Size = { width: number; height: number };
export type Spot = Point & { width: number; height: number };

// Changes smaller than this are noise of the video encoder.
const LUMA_STEP = 32;
const CELL = 4;
// More separate changes than this are not a pointer over a still desktop.
const MAX_SPOTS = 12;
// The picture shows a movement about this late.
const DELAY_MS = 150;
const HISTORY_MS = 1000;
const EDGE = 48;
// A caret or a clock changes in the same place again and again.
const BLINK_MS = 5000;
const BLINK_CHANGES = 3;
const BLINK_REACH = 12;
// After so many looks that do not go on from where the pointer was found, it
// was something else.
const MAX_MISSES = 2;

const isSamePlace = (a: Point, b: Point) => Math.hypot(a.x - b.x, a.y - b.y) < BLINK_REACH;

export function toLuma(pixels: Uint8ClampedArray): Uint8Array {
  const luma = new Uint8Array(pixels.length / 4);
  for (let i = 0, p = 0; i < luma.length; i++, p += 4) {
    luma[i] = (pixels[p] * 77 + pixels[p + 1] * 150 + pixels[p + 2] * 29) >> 8;
  }
  return luma;
}

// The places that differ between two frames, in pixels of those frames.
export function findChanges(before: Uint8Array, after: Uint8Array, size: Size): Spot[] {
  const columns = Math.ceil(size.width / CELL);
  const rows = Math.ceil(size.height / CELL);
  const counts = new Uint8Array(columns * rows);
  for (let y = 0, i = 0; y < size.height; y++) {
    const row = ((y / CELL) | 0) * columns;
    for (let x = 0; x < size.width; x++, i++) {
      if (Math.abs(before[i] - after[i]) >= LUMA_STEP) counts[row + ((x / CELL) | 0)]++;
    }
  }
  const spots: Spot[] = [];
  const stack: number[] = [];
  for (let start = 0; start < counts.length; start++) {
    if (counts[start] < 2) continue;
    let left = columns;
    let top = rows;
    let right = 0;
    let bottom = 0;
    counts[start] = 0;
    stack.push(start);
    while (stack.length > 0) {
      const cell = stack.pop()!;
      const cx = cell % columns;
      const cy = (cell / columns) | 0;
      left = Math.min(left, cx);
      right = Math.max(right, cx);
      top = Math.min(top, cy);
      bottom = Math.max(bottom, cy);
      for (let y = Math.max(0, cy - 1); y <= Math.min(rows - 1, cy + 1); y++) {
        for (let x = Math.max(0, cx - 1); x <= Math.min(columns - 1, cx + 1); x++) {
          const next = y * columns + x;
          if (counts[next] < 2) continue;
          counts[next] = 0;
          stack.push(next);
        }
      }
    }
    const width = (right - left + 1) * CELL;
    const height = (bottom - top + 1) * CELL;
    spots.push({ x: left * CELL + width / 2, y: top * CELL + height / 2, width, height });
  }
  return spots;
}

// The place the pointer went to, or null. How late the picture is varies, so
// `sent` is the movement of a longer time around the two frames, of which
// `share` lies between them. `gain` is how far one step of it moves the pointer
// and `last` where the pointer was found before. Until then `earlier`, the
// changes between the frames before these, help: a slow pointer leaves one
// change, not two, and only its way from look to look tells it from others.
// Everything is in pixels of the picture.
type Search = {
  sent: Point;
  share: number;
  gain: number;
  last: Point | null;
  earlier: Spot[];
  largest: number;
};

export function choosePointer(
  changes: Spot[],
  { sent, share, gain, last, earlier, largest }: Search
): { to: Point; from: Point | null } | null {
  const length = Math.hypot(sent.x, sent.y);
  if (length === 0 || changes.length === 0) return null;
  const reach = length * gain;
  const small = (spot: Spot) => spot.width <= largest && spot.height <= largest;
  const spots = changes.filter(small);
  const starts = last ? spots : [...spots, ...earlier.filter(small)];
  const near = (spot: Point) =>
    last !== null && Math.hypot(spot.x - last.x, spot.y - last.y) <= largest / 2 + reach / 2;
  let best: { to: Point; from: Point | null } | null = null;
  let bestScore = 0.4;
  for (const from of starts) {
    for (const to of spots) {
      const x = to.x - from.x;
      const y = to.y - from.y;
      const distance = Math.hypot(x, y);
      if (distance === 0) continue;
      const along = (x * sent.x + y * sent.y) / (distance * length);
      if (along < 0.7) continue;
      // How many times too short or too far.
      const off = Math.max(1, distance / reach, (reach * share) / distance);
      const score = along - 0.5 * Math.log(off) + (last === null ? 0 : near(from) ? 1 : -0.5);
      if (score > bestScore) {
        bestScore = score;
        best = { to: { x: to.x, y: to.y }, from: { x: from.x, y: from.y } };
      }
    }
  }
  if (best) return best;
  // Both places overlap after a short way.
  const close = spots.filter(near);
  return close.length === 1 ? { to: { x: close[0].x, y: close[0].y }, from: null } : null;
}

export function createPointerTracker(picture: Size, start: Point) {
  let position = { ...start };
  let last: Point | null = null;
  let gain = 1;
  let earlier: Spot[] = [];
  let misses = 0;
  let history: (Point & { at: number })[] = [];
  let seen: (Point & { at: number })[] = [];

  const keep = (point: Point) => ({
    x: Math.min(picture.width, Math.max(0, point.x)),
    y: Math.min(picture.height, Math.max(0, point.y))
  });
  const sentBetween = (from: number, to: number) =>
    history.reduce(
      (sum, step) =>
        step.at > from && step.at <= to ? { x: sum.x + step.x, y: sum.y + step.y } : sum,
      { x: 0, y: 0 }
    );

  return {
    get position() {
      return position;
    },
    moved(x: number, y: number, at: number) {
      history = history.filter((step) => at - step.at < HISTORY_MS);
      history.push({ x, y, at });
      position = keep({ x: position.x + x * gain, y: position.y + y * gain });
    },
    changed(changes: Spot[], before: number, now: number) {
      // A film or a game: comparing hundreds of places would hold up the page.
      if (changes.length > MAX_SPOTS) {
        earlier = [];
        if (++misses >= MAX_MISSES) last = null;
        return;
      }
      seen = seen.filter((spot) => now - spot.at < BLINK_MS);
      const fresh = changes.filter(
        (spot) => seen.filter((old) => isSamePlace(old, spot)).length < BLINK_CHANGES
      );
      const found = choosePointer(fresh, {
        sent: sentBetween(before - 2 * DELAY_MS, now),
        share: (now - before) / (now - before + 2 * DELAY_MS),
        gain,
        last,
        earlier,
        largest: Math.max(48, picture.width / 20)
      });
      // Not the pointer itself: a slow one stays about one place for long.
      seen.push(
        ...changes
          .filter((spot) => !found || !isSamePlace(found.to, spot))
          .map(({ x, y }) => ({ x, y, at: now }))
      );
      earlier = fresh;
      if (!found) {
        // Something else moved, or the pointer did and it was not where we thought.
        if (fresh.length > 1 && ++misses >= MAX_MISSES) last = null;
        return;
      }
      misses = 0;
      const sent = sentBetween(before - DELAY_MS, now - DELAY_MS);
      const length = Math.hypot(sent.x, sent.y);
      // An edge of the screen stops the pointer, whatever was sent.
      const inside =
        found.to.x > EDGE &&
        found.to.y > EDGE &&
        found.to.x < picture.width - EDGE &&
        found.to.y < picture.height - EDGE;
      if (found.from && last && inside && length > 10) {
        const ratio = Math.hypot(found.to.x - found.from.x, found.to.y - found.from.y) / length;
        gain += (Math.min(5, Math.max(0.2, ratio)) - gain) * 0.3;
      }
      last = found.to;
      // What the picture does not show yet.
      const ahead = sentBetween(now - DELAY_MS, now);
      position = keep({ x: last.x + ahead.x * gain, y: last.y + ahead.y * gain });
    }
  };
}
