import { useSyncExternalStore } from 'react';

import {
  maxComputerFiles,
  sendFiles,
  type FileTransfer,
  type TransferOptions,
  type TransferSocket
} from '@/lib/computer-files.ts';
import { getBaseUrl } from '@/lib/service.ts';

// The files on their way to the computer. One transfer at a time, kept
// outside the page: leaving the remote screen does not stop it.
let transfer: FileTransfer | undefined;
let cancel: (() => void) | undefined;
const listeners = new Set<() => void>();

const publish = (next: FileTransfer | undefined) => {
  transfer = next;
  for (const listener of listeners) listener();
};

export const computerTransferRuns = () => Boolean(transfer && !transfer.ended);

// Names a batch of files for the computer: letters, digits and hyphens. Not
// crypto.randomUUID, which plain HTTP does not have.
export const transferKey = () =>
  [...crypto.getRandomValues(new Uint8Array(12))]
    .map((byte) => byte.toString(16).padStart(2, '0'))
    .join('');

// false: a transfer still runs, or there is nothing to send or too much.
// ended gets the last state.
export function startComputerTransfer(
  files: readonly File[],
  options?: TransferOptions,
  ended?: (transfer: FileTransfer) => void
) {
  if (computerTransferRuns() || files.length === 0 || files.length > maxComputerFiles) return false;
  cancel = sendFiles(
    files,
    () => new WebSocket(`${getBaseUrl('ws')}/api/vm/computer-agent/files`) as TransferSocket,
    (next) => {
      publish(next);
      if (next.ended) ended?.(next);
    },
    options
  );
  return true;
}

// To the Downloads folder. The files go on after a break where the program
// on the computer can do that.
export const sendToDownloads = (files: readonly File[], exchange: boolean) =>
  startComputerTransfer(files, exchange ? { key: transferKey(), target: 'downloads' } : undefined);

export const cancelComputerTransfer = () => cancel?.();

export function dismissComputerTransfer() {
  if (transfer?.ended) publish(undefined);
}

const subscribe = (listener: () => void) => {
  listeners.add(listener);
  return () => {
    listeners.delete(listener);
  };
};

export const useComputerTransfer = () => useSyncExternalStore(subscribe, () => transfer);
