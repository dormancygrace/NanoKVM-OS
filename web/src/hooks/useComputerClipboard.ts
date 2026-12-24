import { useSyncExternalStore } from 'react';

import {
  copiedContentUrl,
  copyFromComputer,
  writeComputerClipboard,
  type CopiedFiles
} from '@/api/computer-agent.ts';
import { writeClipboardText } from '@/lib/clipboard.ts';
import { clipboardBytes, maxClipboardBytes, maxLongTextBytes } from '@/lib/computer-agent.ts';
import { sameFiles, type FileTransfer, type TransferTarget } from '@/lib/computer-files.ts';

import { startComputerTransfer, transferKey } from './useComputerTransfer.ts';

// This browser's clipboard and the computer's as one: the later copy wins,
// wherever it was made. A page may not look into its own clipboard, so it
// goes by when the clipboard could have changed: something copied on the page
// itself, or another window that was used meanwhile.

const sameText = (a: string, b: string) => a.replace(/\r\n/g, '\n') === b.replace(/\r\n/g, '\n');

// When this browser's clipboard could last have changed.
let changed = performance.now();
// The text that is known to have been in it, and since when. files: it is the
// list of files that were copied at the computer, which has the files itself.
let known: { text: string; at: number; files: boolean } | undefined;

export function watchOwnClipboard() {
  const maybeChanged = () => {
    changed = performance.now();
  };
  // A copy is a new one also when its text is the same.
  const copied = () => {
    maybeChanged();
    known = undefined;
  };
  window.addEventListener('focus', maybeChanged);
  document.addEventListener('copy', copied);
  document.addEventListener('cut', copied);
  return () => {
    window.removeEventListener('focus', maybeChanged);
    document.removeEventListener('copy', copied);
    document.removeEventListener('cut', copied);
  };
}

// ok, or kept: the computer has what the paste is to bring. shown: the card
// of the transfer says what went wrong.
export type PutResult = 'ok' | 'kept' | 'busy' | 'toolong' | 'denied' | 'failed' | 'shown';

// What this page sent last, so that pasting it again sends nothing.
let lastText: { text: string; key: string } | undefined;
let lastFiles: { files: File[]; key: string } | undefined;

const transferred = (files: File[], target: TransferTarget, key: string, at: number) =>
  new Promise<PutResult>((resolve) => {
    const ended = ({ placed }: FileTransfer) =>
      resolve(placed === 'ok' || placed === 'kept' ? placed : 'shown');
    const since = () => Math.round(performance.now() - at);
    if (!startComputerTransfer(files, { key, target, since }, ended)) resolve('busy');
  });

// Puts the text into the computer's clipboard. always: also when the computer
// has something later, because the person asked for this text.
export async function putText(text: string, always = false): Promise<PutResult> {
  const bytes = clipboardBytes(text);
  if (bytes > maxLongTextBytes) return 'toolong';
  if (!known || !sameText(known.text, text)) known = { text, at: changed, files: false };
  else if (known.files && !always) return 'kept';
  const at = always ? performance.now() : known.at;
  if (bytes > maxClipboardBytes) {
    if (lastText?.text !== text) lastText = { text, key: transferKey() };
    return transferred([new File([text], 'clipboard.txt')], 'text', lastText.key, at);
  }
  const rsp = await writeComputerClipboard(text, Math.round(performance.now() - at));
  if (rsp.code !== 0) return rsp.msg === 'denied' ? 'denied' : 'failed';
  return rsp.data.kept ? 'kept' : 'ok';
}

export async function putFiles(files: File[]): Promise<PutResult> {
  const at = changed;
  const before = lastFiles;
  const again = before && (await sameFiles(before.files, files));
  const sent = again ? before : { files, key: transferKey() };
  lastFiles = sent;
  return transferred(files, 'files', sent.key, at);
}

type Taken =
  | { kind: '' }
  | { kind: 'text'; text: string; truncated: boolean }
  | { kind: 'files'; files: CopiedFiles }
  | { kind: 'problem'; problem: string };

async function takeFromComputer(wait: number): Promise<Taken> {
  const rsp = await copyFromComputer(wait);
  if (rsp.code !== 0) return { kind: 'problem', problem: rsp.msg };
  const { data } = rsp;
  if (data.kind === 'files') return { kind: 'files', files: data };
  if (data.kind === '') return { kind: '' };
  let { text } = data;
  if (data.offer) {
    const answer = await fetch(copiedContentUrl(data.offer), { credentials: 'include' });
    if (!answer.ok) return { kind: 'problem', problem: 'failed' };
    text = await answer.text();
  }
  return { kind: 'text', text, truncated: data.truncated };
}

// What the page shows of it: files to download, and a text that this browser
// did not take by itself.
export type Copied = { files?: CopiedFiles; text?: string };
let copied: Copied = {};
const listeners = new Set<() => void>();
export function showCopied(next: Copied) {
  copied = next;
  for (const listener of listeners) listener();
}
const subscribe = (listener: () => void) => {
  listeners.add(listener);
  return () => {
    listeners.delete(listener);
  };
};
export const copiedText = () => copied.text !== undefined;
export const useCopied = () => useSyncExternalStore(subscribe, () => copied);

// Safari lets a page write to the clipboard only within the key press or the
// click, so the write starts at once and gets the text later.
const writesLater = () =>
  window.isSecureContext &&
  typeof ClipboardItem === 'function' &&
  /^((?!chrome|chromium|android|crios|fxios|edg).)*safari/i.test(navigator.userAgent);

// Copies the computer's clipboard to this browser's: a text, or the names of
// files, which can be downloaded. '' when nothing was copied within the wait.
export async function bringFromComputer(
  wait: number
): Promise<'' | 'text' | 'truncated' | 'files' | { problem: string }> {
  const taken = takeFromComputer(wait);
  const own = (what: Taken) =>
    what.kind === 'text'
      ? what.text
      : what.kind === 'files'
        ? what.files.names.join('\n')
        : undefined;
  let written: Promise<boolean> | undefined;
  if (writesLater()) {
    const content = taken.then((what) => {
      const text = own(what);
      if (text === undefined) throw new Error('nothing was copied');
      return new Blob([text], { type: 'text/plain' });
    });
    written = navigator.clipboard.write([new ClipboardItem({ 'text/plain': content })]).then(
      () => true,
      () => false
    );
  }
  const what = await taken;
  if (what.kind === 'problem') return { problem: what.problem };
  const text = own(what);
  if (text === undefined) return '';
  written ??= writeClipboardText(text).then(
    () => true,
    () => false
  );
  const done = await written;
  if (done) known = { text, at: performance.now(), files: what.kind === 'files' };
  showCopied(what.kind === 'files' ? { files: what.files } : done ? {} : { text });
  if (what.kind === 'files') return 'files';
  return what.kind === 'text' && what.truncated ? 'truncated' : 'text';
}
