import assert from 'node:assert/strict';
import test from 'node:test';

import {
  choosePointer,
  createPointerTracker,
  findChanges
} from '../src/pages/desktop/screen/pointer-finder.ts';
import { createTwoFingers } from '../src/pages/desktop/screen/two-fingers.ts';
import {
  clampView,
  followView,
  nearestPoint,
  settleView,
  wholeView,
  zoomView
} from '../src/pages/desktop/screen/view-zoom.ts';

const box = { width: 400, height: 800 };
const picture = { width: 400, height: 225 };
const touches = (...points) =>
  points.map(([clientX, clientY], identifier) => ({ identifier, clientX, clientY }));

test('the point between the fingers stays under them', () => {
  const at = { x: 100, y: 40 };
  const view = zoomView({ scale: 2, x: 30, y: -10 }, at, { x: 90, y: 60 }, 1.5);
  assert.equal(view.scale, 3);
  // The same point of the picture, before and after.
  assert.equal((90 - view.x) / 3, (at.x - 30) / 2);
  assert.equal((60 - view.y) / 3, (at.y + 10) / 2);
});

test('the scale stays within its limits and the picture within reach', () => {
  assert.equal(zoomView(wholeView, { x: 0, y: 0 }, { x: 0, y: 0 }, 0.5).scale, 1);
  assert.equal(zoomView(wholeView, { x: 0, y: 0 }, { x: 0, y: 0 }, 50).scale, 8);
  assert.deepEqual(clampView({ scale: 1, x: 50, y: 50 }, box, picture), wholeView);
  // Half of what is wider than the console, and a quarter of the console more.
  assert.deepEqual(clampView({ scale: 2, x: 999, y: -999 }, box, picture), {
    scale: 2,
    x: 300,
    y: -200
  });
  assert.equal(settleView({ scale: 1.04, x: 3, y: 3 }), wholeView);
  assert.equal(settleView({ scale: 1.5, x: 3, y: 3 }).scale, 1.5);
});

test('a pinch beside the picture enlarges its nearest edge', () => {
  const at = { x: 10, y: -300 };
  assert.deepEqual(nearestPoint(wholeView, at, picture), { x: 10, y: -112.5 });
  assert.deepEqual(nearestPoint({ scale: 2, x: 0, y: 0 }, at, picture), { x: 10, y: -225 });
  assert.deepEqual(nearestPoint(wholeView, { x: 10, y: 20 }, picture), { x: 10, y: 20 });
});

test('the view moves only for a pointer near its edge', () => {
  const view = { scale: 2, x: 0, y: 0 };
  assert.deepEqual(followView(view, { x: 40, y: 0 }, box, picture), view);
  assert.deepEqual(followView(view, { x: 90, y: 0 }, box, picture), { scale: 2, x: -80, y: 0 });
  // The corner of the picture comes into the middle half too.
  const corner = followView(view, { x: 200, y: 112 }, box, picture);
  assert.equal(corner.x + 200 * 2, 100);
});

test('two fingers: a pinch and a drag are told apart', () => {
  const fingers = createTwoFingers();
  fingers.start(touches([100, 100], [200, 100]));
  assert.equal(fingers.move(touches([97, 100], [203, 100])).kind, 'wait');
  const pinch = fingers.move(touches([80, 100], [220, 100]));
  assert.equal(pinch.kind, 'pinch');
  assert.equal(pinch.ratio, 1.4);

  fingers.start(touches([100, 100], [200, 100]));
  // Slow steps before the drag threshold must not count the same distance repeatedly.
  for (let dy = 1; dy <= 7; dy++) fingers.move(touches([100, 100 + dy], [200, 100 + dy]));
  const drag = fingers.move(touches([102, 120], [203, 122]));
  assert.deepEqual([drag.kind, drag.ratio], ['drag', 1]);
  assert.equal(drag.to.y - drag.from.y, 21);
  // The fingers part after all, without a jump of the scale.
  const late = fingers.move(touches([79, 121], [221, 122]));
  assert.deepEqual([late.kind, late.ratio], ['pinch', 1]);
});

test('two fingers: a scroll there and back stays a scroll', () => {
  const fingers = createTwoFingers();
  fingers.start(touches([100, 100], [200, 100]));
  for (const y of [150, 200, 250, 200, 150, 105]) {
    const spread = Math.abs(250 - y) < 60 ? 0 : 45;
    assert.equal(fingers.move(touches([100, y], [200 + spread, y])).kind, 'drag');
  }
});

test('two fingers: one that stays while the other moves is a pinch', () => {
  const fingers = createTwoFingers();
  fingers.start(touches([100, 100], [200, 100]));
  assert.equal(fingers.move(touches([100, 100], [212, 100])).kind, 'pinch');
  assert.equal(fingers.move(touches([100, 100])), null);
  fingers.start(touches([1, 1], [2, 2], [3, 3]));
  assert.equal(fingers.move(touches([1, 1], [2, 2], [3, 3])), null);
});

test('changes between two frames are grouped into places', () => {
  const size = { width: 80, height: 40 };
  const before = new Uint8Array(80 * 40);
  const after = before.slice();
  const block = (frame, left, top) => {
    for (let y = top; y < top + 8; y++)
      for (let x = left; x < left + 8; x++) frame[y * 80 + x] = 200;
  };
  block(before, 8, 8);
  block(after, 48, 24);
  after[79] = 255;
  assert.deepEqual(findChanges(before, after, size), [
    { x: 12, y: 12, width: 8, height: 8 },
    { x: 52, y: 28, width: 8, height: 8 }
  ]);
});

const spot = (x, y, side = 24) => ({ x, y, width: side, height: side });

test('the pointer is the place in the direction that was sent', () => {
  const about = {
    sent: { x: 50, y: 0 },
    share: 0.25,
    gain: 1,
    last: null,
    earlier: [],
    largest: 96
  };
  assert.deepEqual(choosePointer([spot(100, 100), spot(180, 100)], about).to, { x: 180, y: 100 });
  const back = { ...about, sent: { x: -50, y: 0 } };
  assert.deepEqual(choosePointer([spot(100, 100), spot(180, 100)], back).to, { x: 100, y: 100 });
  // Where it was found before decides between two pairs.
  const crowd = [spot(100, 100), spot(160, 100), spot(100, 500), spot(160, 500)];
  const known = { ...about, last: { x: 101, y: 499 } };
  assert.deepEqual(choosePointer(crowd, known).to, { x: 160, y: 500 });
  // A window that opened, a blinking caret, a film.
  assert.equal(choosePointer([spot(100, 100, 400)], about), null);
  assert.equal(choosePointer([spot(100, 100)], about), null);
  assert.equal(choosePointer(crowd, { ...about, sent: { x: 0, y: 0 } }), null);
  // A slow pointer: one change after another.
  const slow = { ...about, sent: { x: 20, y: 0 }, earlier: [spot(90, 100), spot(900, 500)] };
  assert.deepEqual(choosePointer([spot(100, 100)], slow).to, { x: 100, y: 100 });
});

test('without a find the sent movement is added up, within the picture', () => {
  const tracker = createPointerTracker({ width: 1920, height: 1080 }, { x: 960, y: 540 });
  tracker.moved(100, -50, 0);
  assert.deepEqual(tracker.position, { x: 1060, y: 490 });
  tracker.moved(5000, 0, 10);
  assert.equal(tracker.position.x, 1920);
});

test('a find corrects the position, with what the picture does not show yet', () => {
  const tracker = createPointerTracker({ width: 1920, height: 1080 }, { x: 960, y: 540 });
  tracker.moved(100, 0, 0);
  tracker.moved(20, 0, 190);
  tracker.changed([spot(300, 300), spot(450, 300)], 100, 200);
  assert.deepEqual(tracker.position, { x: 470, y: 300 });
});

test('a wrong find is given up, a blinking caret is ignored', () => {
  const tracker = createPointerTracker({ width: 1920, height: 1080 }, { x: 960, y: 540 });
  // A caret blinks in one place while the pointer goes right by 40 every time.
  for (let i = 1; i <= 12; i++) {
    tracker.moved(40, 0, i * 100 - 60);
    const pointer = [spot(300 + (i - 1) * 40, 800), spot(300 + i * 40, 800)];
    tracker.changed(i % 2 ? [...pointer, spot(640, 900)] : pointer, (i - 1) * 100, i * 100);
  }
  assert.equal(tracker.position.y, 800);
  assert.ok(Math.abs(tracker.position.x - 780) < 90, String(tracker.position.x));
  // It goes on somewhere else: the page scrolled, or the find was wrong.
  for (let i = 13; i <= 16; i++) {
    tracker.moved(40, 0, i * 100 - 60);
    const pointer = [spot(1000 + (i - 1) * 40, 200), spot(1000 + i * 40, 200)];
    tracker.changed(pointer, (i - 1) * 100, i * 100);
  }
  assert.equal(tracker.position.y, 200);
});

test('a film is given up at once', () => {
  const tracker = createPointerTracker({ width: 1920, height: 1080 }, { x: 960, y: 540 });
  const film = Array.from({ length: 2000 }, (_, i) => spot((i % 50) * 38, Math.floor(i / 50) * 27));
  // A busy frame must be discarded by count alone. No wall-clock budget.
  Object.defineProperty(film, 0, { get: () => assert.fail('inspected a spot in a busy frame') });
  for (let i = 1; i <= 50; i++) {
    tracker.moved(1, 0, i * 100);
    tracker.changed(film, (i - 1) * 100, i * 100);
  }
  assert.deepEqual(tracker.position, { x: 1010, y: 540 });
});

test('a slow pointer stays found', () => {
  const tracker = createPointerTracker({ width: 1920, height: 1080 }, { x: 960, y: 540 });
  tracker.moved(100, 0, 40);
  tracker.changed([spot(400, 700), spot(500, 700)], 0, 100);
  // The computer goes two pixels for one sent: adding up falls behind by 30.
  let x = 500;
  for (let i = 5; i < 35; i++) {
    x -= 2;
    tracker.moved(-1, 0, i * 100);
    tracker.changed([spot(x, 700)], (i - 1) * 100, i * 100);
  }
  assert.ok(Math.abs(tracker.position.x - x) < 6, `${tracker.position.x} for ${x}`);
});
