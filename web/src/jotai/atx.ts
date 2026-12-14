import { atom } from 'jotai';

// The host's buttons are pressed through ATX (System > Device): the toolbar
// shows the power button. null until the live status answered.
export const atxEnabledAtom = atom<boolean | null>(null);

// The host's LEDs are read through ATX (System > Device): the LED indicators
// and the host's power status. null until the live status answered.
export const atxLedsAtom = atom<boolean | null>(null);

// performance.now() of the last switch in this tab: a live status requested
// before it may predate the change and is not applied.
export const atxLocalChange = { at: Number.NEGATIVE_INFINITY };
