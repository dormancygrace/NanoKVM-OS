import type { SerialPort } from '@/api/hid-backend.ts';
import { http } from '@/lib/http.ts';

export const kvmSwitchEvent = 'kvm-switch';

export type KvmSwitchStatus = {
  enabled: boolean;
  device: string;
  variant: 1 | 2 | 3;
  baud: number;
  confirmTimeoutMs: number;
  settleMinMs: number;
  settleTimeoutMs: number;
  // one for every channel the switch has
  names: string[];
  channelEnabled: boolean[];
  // the colour of each channel's mark, "#rrggbb"; "" for the colour of its number
  colors: string[];
  // the last change was made with the switch's own buttons: to which channel, from which (0: not known), when
  manual: { channel: number; previous: number; at: string } | null;
  // how many channels the switch has: 2, 4 or 8
  channels: number;
  // stopped, offline (the port cannot be used), silent (open, nothing heard), online
  link: string;
  lastError: string;
  // the channel the switch last said is active; 0: unknown
  channel: number;
  // the switch itself said so since the last command
  confirmed: boolean;
  // the channel last asked for and not confirmed; 0: none
  requested: number;
  // "", releasing, switching, settling
  switching: string;
  warning: string;
  // whether this protocol variant confirms a change
  confirms: boolean;
  videoSignal: boolean | null;
  // the channel whose computer the input goes to; 0: none yet
  target?: number;
  // which computer is connected is not known: no input is taken until the switch reports or a person says
  inputHeld?: boolean;
  // the channel that was asked for when the input was stopped; 0: none
  pending?: number;
  // names the hold in force: sent back with the confirmation, so that an answer to an earlier question is not
  // taken for this one
  pendingId?: number;
  ports?: SerialPort[];
};

// name<n>: the name of channel n; color<n>: its colour ("" for the default); enabled<n>: whether it is
// offered (n from 1).
type ChannelSettings = Partial<
  Record<`name${number}` | `color${number}`, string> & Record<`enabled${number}`, boolean>
>;

export type KvmSwitchSettings = ChannelSettings & {
  enabled?: boolean;
  device?: string;
  variant?: number;
  baud?: number;
  confirmTimeoutMs?: number;
  settleMinMs?: number;
  settleTimeoutMs?: number;
  // 2, 4 or 8
  channels?: number;
};

export type KvmSwitchResult = {
  switched: boolean;
  confirmed: boolean;
  usbReady: boolean;
  // the switch cannot say that it followed: a person has to say which computer is on the screen
  needsConfirmation?: boolean;
};

export function getKvmSwitch() {
  return http.get<KvmSwitchStatus>('/api/kvm-switch');
}

export function selectKvmChannel(channel: number, force = false) {
  return http.post<KvmSwitchStatus & { result: KvmSwitchResult }>('/api/kvm-switch/select', {
    channel,
    force
  });
}

// A person says that channel is the computer on the screen, when the switch could not.
export function confirmKvmChannel(channel: number, id: number) {
  return http.post<KvmSwitchStatus>('/api/kvm-switch/confirm', { channel, id });
}

export function setKvmSwitch(settings: KvmSwitchSettings) {
  return http.post<KvmSwitchStatus>('/api/kvm-switch/settings', settings);
}
