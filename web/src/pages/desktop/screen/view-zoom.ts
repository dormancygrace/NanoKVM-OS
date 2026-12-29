// The picture enlarged with two fingers. A view places the picture in the
// console: `scale` enlarges it, `x` and `y` move its centre from the centre of
// the console, in CSS pixels. Points below are counted from that centre too.
export type View = { scale: number; x: number; y: number };
export type Size = { width: number; height: number };
export type Point = { x: number; y: number };

export const wholeView: View = { scale: 1, x: 0, y: 0 };
export const MAX_SCALE = 8;
// Below this an enlargement is an accident: the whole picture comes back.
const MIN_SCALE = 1.05;
// How far an edge may come off the edge of the console, as a part of the
// console. It brings a corner of the picture out from under the on-screen
// keyboard, the scale button or a finger.
const SLACK = 0.25;

const limit = (value: number, max: number) => Math.min(max, Math.max(-max, value));

// `picture` is the size of the picture at scale 1.
export function clampView(view: View, box: Size, picture: Size): View {
  const scale = Math.min(MAX_SCALE, Math.max(1, view.scale));
  // Grows with the scale, so that the picture does not jump as a pinch starts.
  const slack = SLACK * Math.min(1, scale - 1);
  const room = (side: 'width' | 'height') =>
    scale === 1 ? 0 : Math.max(0, (picture[side] * scale - box[side]) / 2) + slack * box[side];
  return { scale, x: limit(view.x, room('width')), y: limit(view.y, room('height')) };
}

// The point of the picture under `from` goes to `to`, enlarged `ratio` times.
export function zoomView(view: View, from: Point, to: Point, ratio: number): View {
  const scale = Math.min(MAX_SCALE, Math.max(1, view.scale * ratio));
  const applied = scale / view.scale;
  return {
    scale,
    x: to.x - (from.x - view.x) * applied,
    y: to.y - (from.y - view.y) * applied
  };
}

// The point of the picture nearest to a finger on the bars beside it: the
// picture must not run away from a pinch that began there.
export function nearestPoint(view: View, point: Point, picture: Size): Point {
  return {
    x: view.x + limit(point.x - view.x, (picture.width * view.scale) / 2),
    y: view.y + limit(point.y - view.y, (picture.height * view.scale) / 2)
  };
}

export function settleView(view: View): View {
  return view.scale < MIN_SCALE ? wholeView : view;
}

// Moves the view only as far as needed to keep a point of the picture, counted
// from the picture's centre at scale 1, in the middle half of the console.
export function followView(view: View, point: Point, box: Size, picture: Size): View {
  const x = view.x + point.x * view.scale;
  const y = view.y + point.y * view.scale;
  return clampView(
    {
      scale: view.scale,
      x: view.x + limit(x, box.width / 4) - x,
      y: view.y + limit(y, box.height / 4) - y
    },
    box,
    picture
  );
}
