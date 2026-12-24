import type { UpdateTrial } from '@/api/updates.ts';

const SEEN_KEY = 'nanokvm-os-undone-update-seen';

export const trialActive = (trial: UpdateTrial | null | undefined) =>
  !!trial && trial.state !== 'none';

// 14:05
export const formatRemaining = (seconds: number) =>
  `${Math.floor(seconds / 60)}:${String(seconds % 60).padStart(2, '0')}`;

export function undoneUpdateSeen(id: string) {
  try {
    return localStorage.getItem(SEEN_KEY) === id;
  } catch {
    return true;
  }
}

export function setUndoneUpdateSeen(id: string) {
  try {
    localStorage.setItem(SEEN_KEY, id);
  } catch {
    /* A private window: the notice may show again. */
  }
}
