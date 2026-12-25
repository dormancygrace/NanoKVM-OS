import assert from 'node:assert/strict';
import test from 'node:test';

import { consoleWindowSize, parseSize } from '../src/lib/console-window.ts';

const display = { width: 1920, height: 1040 };

test('the first window has the shape of the picture and fits the display', () => {
  for (const picture of [
    { width: 1920, height: 1080 },
    { width: 1024, height: 768 },
    { width: 3440, height: 1440 },
    { width: 1080, height: 1920 }
  ]) {
    const size = consoleWindowSize(display, picture);
    assert.ok(size.width <= display.width && size.height <= display.height);
    if (picture.width > picture.height)
      assert.ok(Math.abs(size.width / size.height - picture.width / picture.height) < 0.01);
  }
});

test('without a picture it is 16:9', () => {
  for (const picture of [undefined, { width: 0, height: 0 }]) {
    const size = consoleWindowSize(display, picture);
    assert.ok(Math.abs(size.width / size.height - 16 / 9) < 0.01);
  }
});

test('the size it was last given wins, within this display', () => {
  const picture = { width: 1024, height: 768 };
  assert.deepEqual(consoleWindowSize(display, picture, { width: 900, height: 700 }), {
    width: 900,
    height: 700
  });
  assert.deepEqual(consoleWindowSize(display, picture, { width: 3800, height: 2000 }), display);
  assert.deepEqual(consoleWindowSize(display, picture, { width: 10, height: 10 }), {
    width: 480,
    height: 300
  });
});

test('a stored size that is none is ignored', () => {
  assert.deepEqual(parseSize('900x700'), { width: 900, height: 700 });
  for (const value of [null, '', 'x', '900', '0x700', 'axb'])
    assert.equal(parseSize(value), undefined);
});
