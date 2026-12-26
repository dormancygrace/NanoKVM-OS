import assert from 'node:assert/strict';
import test from 'node:test';

import { handledByLocalControl, watchLocalFocus } from '../src/lib/local-focus.ts';

// A document reduced to what the watcher uses.
class FakeDocument extends EventTarget {
  activeElement = null;
  focus(element) {
    if (this.activeElement) this.dispatchEvent(new Event('focusout'));
    this.activeElement = element;
    if (element) this.dispatchEvent(new Event('focusin'));
  }
  press() {
    this.dispatchEvent(new Event('keydown'));
  }
  point() {
    this.dispatchEvent(new Event('pointerdown'));
  }
}

const button = { closest: (selector) => (selector.includes('button') ? button : null) };
const video = { closest: () => null };

test('a control reached with the keyboard keeps its keys', () => {
  const doc = new FakeDocument();
  const focus = watchLocalFocus(doc);
  doc.press(); // Tab
  doc.focus(button);
  assert.equal(focus.active(), true);
  doc.press(); // Enter, Space and the next Tab stay with the control
  assert.equal(focus.active(), true);
  focus.dispose();
});

test('capture resumes when the focus leaves the control', () => {
  const doc = new FakeDocument();
  const focus = watchLocalFocus(doc);
  doc.press();
  doc.focus(button);
  doc.focus(video);
  assert.equal(focus.active(), false);
  doc.focus(null);
  assert.equal(focus.active(), false);
  focus.dispose();
});

test('a control focused by a click does not take the keys', () => {
  const doc = new FakeDocument();
  const focus = watchLocalFocus(doc);
  doc.press(); // typing for the host
  doc.point();
  doc.focus(button);
  assert.equal(focus.active(), false);
  doc.press(); // still for the host
  assert.equal(focus.active(), false);
  // Inside a modal dialog the focus is local even after a click.
  const send = { closest: (selector) => (selector.includes('aria-modal') ? send : null) };
  doc.point();
  doc.focus(send);
  assert.equal(focus.active(), true);
  focus.dispose();
});

test('a window that gets the focus back leaves its control as it was', () => {
  for (const reached of [false, true]) {
    const doc = new FakeDocument();
    const focus = watchLocalFocus(doc);
    if (reached) doc.press();
    doc.focus(button);
    if (!reached) doc.press(); // typing for the host
    doc.dispatchEvent(new Event('focusout'));
    doc.dispatchEvent(new Event('focusin'));
    assert.equal(focus.active(), reached);
    focus.dispose();
  }
});

test('using the pointer returns the keys to the host', () => {
  const doc = new FakeDocument();
  const focus = watchLocalFocus(doc);
  doc.press();
  doc.focus(button);
  doc.point();
  assert.equal(focus.active(), false);
  focus.dispose();
});

test('a dialog that gives the focus back after a key press counts as keyboard', () => {
  const doc = new FakeDocument();
  const focus = watchLocalFocus(doc);
  doc.focus(video);
  doc.press(); // Escape closes the dialog
  doc.focus(button); // the dialog restores the focus
  assert.equal(focus.active(), true);
  focus.dispose();
});

test('nothing is watched after dispose', () => {
  const doc = new FakeDocument();
  const focus = watchLocalFocus(doc);
  focus.dispose();
  doc.press();
  doc.focus(button);
  assert.equal(focus.active(), false);
});

test('a key a slider has used is not forwarded; an unused one is', () => {
  const slider = { closest: (selector) => (selector.includes('[role="slider"]') ? slider : null) };
  assert.equal(handledByLocalControl({ defaultPrevented: true, target: slider }), true);
  assert.equal(handledByLocalControl({ defaultPrevented: false, target: slider }), false);
  assert.equal(handledByLocalControl({ defaultPrevented: true, target: video }), false);
});
