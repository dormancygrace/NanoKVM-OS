import { atom } from 'jotai';

import type { UpdateNotice, UpdateTrial } from '@/api/updates.ts';

// Filled by the update notification (admins) and the Updates page.
export const updateNoticeAtom = atom<UpdateNotice | null>(null);

// Filled by the trial notification (admins) and the Updates page. receivedAt
// is this browser's clock, for the countdown.
export const updateTrialAtom = atom<(UpdateTrial & { receivedAt: number }) | null>(null);
