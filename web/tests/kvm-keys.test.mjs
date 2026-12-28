import assert from 'node:assert/strict';
import test from 'node:test';

import { SequenceRecorder } from '../src/lib/kvm-keys.ts';

const record = (steps) => {
  const recorder = new SequenceRecorder();
  for (const step of steps.split(' ')) {
    if (step[0] === '-') recorder.up(step.slice(1));
    else recorder.down(step);
  }
  return recorder.sequence;
};

test('taps are recorded one after another', () => {
  assert.equal(
    record('ScrollLock -ScrollLock ScrollLock -ScrollLock Digit2 -Digit2'),
    'ScrollLock ScrollLock Digit2'
  );
});

test('keys held together are one press, and a repeat of a held key is none', () => {
  assert.equal(
    record('ControlLeft AltLeft AltLeft KeyA -KeyA -AltLeft -ControlLeft'),
    'ControlLeft+AltLeft+KeyA'
  );
  assert.equal(
    record('ControlLeft KeyC -KeyC KeyV -KeyV -ControlLeft'),
    'ControlLeft+KeyC ControlLeft+KeyV'
  );
});

test('fast typing that overlaps keeps the order of the keys', () => {
  assert.equal(
    record('ControlLeft -ControlLeft ControlLeft -ControlLeft Digit1 Enter -Digit1 -Enter'),
    'ControlLeft ControlLeft Digit1 Enter'
  );
});

test('a key that goes up without having gone down here is not recorded', () => {
  assert.equal(record('-Enter KeyA -KeyA'), 'KeyA');
});

test('no more is recorded than the server takes', () => {
  assert.equal(record(Array(20).fill('KeyA -KeyA').join(' ')).split(' ').length, 16);
});
