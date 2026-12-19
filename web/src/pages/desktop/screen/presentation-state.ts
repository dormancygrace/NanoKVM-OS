import { atom } from 'jotai';

import { readSettings, type Settings, type Status } from './render-policy';

const backendKey = 'nano-kvm-renderer';
const qualityKey = 'nano-kvm-scaling';
const preference = atom(
  readSettings(
    localStorage.getItem(backendKey),
    localStorage.getItem(qualityKey),
    localStorage.getItem('nano-kvm-video-smoothing')
  )
);
export const rendererSettingsAtom = atom(
  (get) => get(preference),
  (_, set, value: Settings) => {
    localStorage.setItem(backendKey, value.backend);
    localStorage.setItem(qualityKey, value.high ? 'high' : 'standard');
    set(preference, value);
  }
);
export const rendererStatusAtom = atom<Status | null>(null);
