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
  ports?: SerialPort[];
};

// name<n>: the name of channel n; enabled<n>: whether it is offered (n from 1).
type ChannelSettings = Partial<
  Record<`name${number}`, string> & Record<`enabled${number}`, boolean>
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

export function setKvmSwitch(settings: KvmSwitchSettings) {
  return http.post<KvmSwitchStatus>('/api/kvm-switch/settings', settings);
}
