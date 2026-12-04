import { atom } from 'jotai';

export const printReceiverAtom = atom<'ready' | 'standby' | 'offline'>('offline');
