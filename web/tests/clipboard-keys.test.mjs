import assert from 'node:assert/strict';
import test from 'node:test';

import {
  clipboardAction,
  computerModifiers,
  differentKeys,
  pastedKind,
  tapKeys
} from '../src/lib/clipboard-keys.ts';

test('the copy and paste keys are those of the browser system', () => {
  const pc = (code, ...held) => clipboardAction(code, held, false);
  const mac = (code, ...held) => clipboardAction(code, held, true);
  assert.equal(pc('KeyC', 'ControlLeft'), 'copy');
  assert.equal(pc('KeyX', 'ControlRight'), 'cut');
  assert.equal(pc('KeyV', 'ControlLeft', 'ShiftLeft'), 'paste');
  assert.equal(pc('Insert', 'ShiftRight'), 'paste');
  assert.equal(pc('Insert', 'ControlLeft'), 'copy');
  assert.equal(mac('KeyV', 'MetaRight'), 'paste');
  for (const keys of [
    ['KeyV'],
    ['KeyV', 'MetaLeft'],
    ['KeyV', 'ControlLeft', 'AltLeft'],
    ['KeyX', 'ControlLeft', 'ShiftLeft'],
    ['KeyA', 'ControlLeft'],
    ['Insert'],
    ['Insert', 'ControlLeft', 'ShiftLeft']
  ])
    assert.equal(pc(...keys), '', keys.join('+'));
  assert.equal(mac('KeyC', 'ControlLeft'), '');
});

test('a computer with other keys gets its own', () => {
  assert.equal(differentKeys(false, 'macos'), true);
  assert.equal(differentKeys(true, 'windows'), true);
  assert.equal(differentKeys(true, 'macos'), false);
  assert.equal(differentKeys(false, 'linux'), false);
  assert.equal(differentKeys(true, ''), false);
  assert.deepEqual(computerModifiers('paste', ['ControlLeft', 'ShiftLeft'], true), [
    'MetaLeft',
    'ShiftLeft'
  ]);
  assert.deepEqual(computerModifiers('copy', ['ControlLeft', 'ShiftLeft'], true), ['MetaLeft']);

  const keys = (...args) =>
    tapKeys(...args).map(([type, code]) => (type === 'keydown' ? '+' : '-') + code);
  assert.deepEqual(keys('KeyC', ['MetaLeft'], ['ControlLeft']), [
    '+MetaLeft',
    '-ControlLeft',
    '+KeyC',
    '-KeyC',
    '+ControlLeft',
    '-MetaLeft'
  ]);
  // Meta is not pressed again: released alone it opens the Start menu.
  assert.deepEqual(keys('KeyV', ['ControlLeft'], ['MetaLeft']), [
    '+ControlLeft',
    '-MetaLeft',
    '+KeyV',
    '-KeyV',
    '-ControlLeft'
  ]);
  assert.deepEqual(keys('KeyV', ['ControlLeft'], ['ControlLeft']), ['+KeyV', '-KeyV']);
  assert.deepEqual(keys('KeyV', ['ControlLeft'], []), [
    '+ControlLeft',
    '+KeyV',
    '-KeyV',
    '-ControlLeft'
  ]);
});

test('a paste is text or files as the program that copied it means', () => {
  assert.equal(pastedKind(1, 'report.pdf', ['text/plain', 'Files']), 'files');
  assert.equal(pastedKind(1, 'a\tb', ['text/plain', 'text/html', 'Files']), 'text');
  assert.equal(pastedKind(1, '', ['text/html', 'Files']), 'files');
  assert.equal(pastedKind(0, 'word', ['text/plain']), 'text');
  assert.equal(pastedKind(0, '', []), '');
});
