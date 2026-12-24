import { useSyncExternalStore } from 'react';

import {
  maxComputerFiles,
  sendFiles,
  type FileTransfer,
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

// false: a transfer still runs, or there is nothing to send or too much.
export function startComputerTransfer(files: readonly File[]) {
  if ((transfer && !transfer.ended) || files.length === 0 || files.length > maxComputerFiles)
    return false;
  cancel = sendFiles(
    files,
    () => new WebSocket(`${getBaseUrl('ws')}/api/vm/computer-agent/files`) as TransferSocket,
    publish
  );
  return true;
}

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
