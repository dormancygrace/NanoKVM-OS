import { atom } from 'jotai';

import * as storage from '@/lib/localstorage.ts';

// The copy and paste keys of the remote console go through this browser's
// clipboard too.
const sharedAtom = atom(storage.getClipboardKeys());
export const clipboardKeysAtom = atom(
  (get) => get(sharedAtom),
  (_, set, on: boolean) => {
    storage.setClipboardKeys(on);
    set(sharedAtom, on);
  }
);

// They become those of the computer's system where it has others: Ctrl on a
// PC, Cmd on a Mac.
const convertedAtom = atom(storage.getClipboardKeysConverted());
export const clipboardKeysConvertedAtom = atom(
  (get) => get(convertedAtom),
  (_, set, on: boolean) => {
    storage.setClipboardKeysConverted(on);
    set(convertedAtom, on);
  }
);
