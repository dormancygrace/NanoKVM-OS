import { atom } from 'jotai';

import { accelerationAtom, browserPreference } from '@/jotai/graphics';

import { readSettings, type Settings, type Status } from './render-policy';

const backend = browserPreference('nano-kvm-renderer');
const quality = browserPreference('nano-kvm-scaling');
const legacy = browserPreference('nano-kvm-video-smoothing');
export const videoPreferenceAtom = atom(
  (get) => readSettings(get(backend), get(quality), get(legacy)),
  (_, set, value: Settings) => {
    set(backend, value.backend);
    set(quality, value.high ? 'high' : 'standard');
  }
);
// Bypass both GPU backends without overwriting the user's selection.
export const rendererSettingsAtom = atom((get): Settings => {
  const settings = get(videoPreferenceAtom);
  return get(accelerationAtom) ? settings : { ...settings, gpu: false };
});
export const rendererStatusAtom = atom<Status | null>(null);
