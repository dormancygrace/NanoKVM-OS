import { useCallback, useEffect } from 'react';
import type { TFunction } from 'i18next';
import { atom, useAtom } from 'jotai';

import {
  getKvmSwitch,
  kvmSwitchEvent,
  type KvmSwitchKind,
  type KvmSwitchStatus
} from '@/api/kvm-switch.ts';
import { client } from '@/lib/websocket.ts';

// The mark of each channel, by its number: on its button and around the screen of its computer.
export const channelColors = [
  '#10b981',
  '#3b82f6',
  '#f59e0b',
  '#ef4444',
  '#8b5cf6',
  '#06b6d4',
  '#ec4899',
  '#84cc16'
];
export const channelColor = (channel: number) =>
  channelColors[(channel - 1) % channelColors.length];

// The colour of a channel of this switch: the one set for it, else the one of its number.
export const colorOf = (status: Pick<KvmSwitchStatus, 'colors'>, channel: number) =>
  status.colors?.[channel - 1] || channelColor(channel);

// "2 · Server B", or the number alone for a channel without a name.
export const channelTitle = (status: Pick<KvmSwitchStatus, 'names'>, channel: number) =>
  [String(channel), status.names[channel - 1]].filter(Boolean).join(' · ');

// A channel that can be chosen: one the switch has, and not switched off in its settings.
export const channelOffered = (
  status: Pick<KvmSwitchStatus, 'channels' | 'channelEnabled'>,
  channel: number
) => channel >= 1 && channel <= status.channels && (status.channelEnabled[channel - 1] ?? true);

// How many channels a switch of this kind can have.
export const channelCounts = (kind: KvmSwitchKind) =>
  kind === 'xh-hk4401' ? [2, 4, 8] : Array.from({ length: 15 }, (_, i) => i + 2);

// Alt with a digit chooses a channel: there is one for the first nine.
export const channelHasKey = (channel: number) => channel <= 9;

// What the switch last said, for everything on the page that shows it (the toolbar's buttons, the frame of the
// screen, the settings).
export const kvmSwitchAtom = atom<KvmSwitchStatus | undefined>(undefined);

// The channel whose computer is on the screen: the one the switch reports, or the one last asked for where
// the switch does not confirm. 0: not known.
export const shownChannel = (status: KvmSwitchStatus) =>
  status.inputHeld
    ? 0
    : status.target ||
      (status.channel && status.confirmed ? status.channel : status.requested || status.channel);

// Whether that channel is established (by the switch's report or by a person), not only asked for.
export const channelSure = (status: KvmSwitchStatus, channel: number) =>
  channel > 0 &&
  !status.inputHeld &&
  (status.target ? status.target === channel : status.confirmed && status.channel === channel);

// Keeps kvmSwitchAtom current while mounted: read now, then every few seconds (seldom while the switch is
// off), and at once when the server says the channel or the state changed.
export function useKvmSwitch() {
  const [status, setStatus] = useAtom(kvmSwitchAtom);

  const adopt = useCallback(
    (next: KvmSwitchStatus) =>
      setStatus((previous) => ({ ports: previous?.ports, outputs: previous?.outputs, ...next })),
    [setStatus]
  );

  const load = useCallback(async () => {
    try {
      const rsp = await getKvmSwitch();
      if (rsp.code !== 0) return false;
      adopt(rsp.data);
      return true;
    } catch {
      return false;
    }
  }, [adopt]);

  const enabled = status?.enabled ?? false;
  useEffect(() => {
    void load();
    const timer = window.setInterval(() => void load(), enabled ? 3000 : 15000);
    const off = client.on(kvmSwitchEvent, (event: { data: unknown }) => {
      try {
        if (typeof event.data !== 'string') return;
        const envelope = JSON.parse(event.data) as { data?: unknown };
        if (typeof envelope.data !== 'string') return;
        adopt(JSON.parse(envelope.data) as KvmSwitchStatus);
      } catch {
        // not ours
      }
    });
    return () => {
      window.clearInterval(timer);
      off();
    };
  }, [load, adopt, enabled]);

  return { status, load, adopt };
}

// What is said of a change made with the switch's own buttons, until the next change made from here.
export function manualChangeText(t: TFunction, status: KvmSwitchStatus) {
  const manual = status.manual;
  if (!manual) return '';
  const at = new Date(manual.at);
  const time = Number.isNaN(at.getTime())
    ? ''
    : at.toLocaleTimeString([], { hour: '2-digit', minute: '2-digit' });
  return t(manual.previous ? 'settings.kvmSwitch.manualWas' : 'settings.kvmSwitch.manual', {
    time,
    previous: manual.previous ? channelTitle(status, manual.previous) : ''
  });
}
