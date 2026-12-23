import type { SerialPort } from '@/api/hid-backend.ts';
import { http } from '@/lib/http.ts';

export const kvmSwitchEvent = 'kvm-switch';

// How the switch is told a channel: an XH-HK4401 on a serial port, a TESmart over the network, keys typed on the
// keyboard behind it, its button pressed through the board's ATX outputs.
export type KvmSwitchKind = 'xh-hk4401' | 'tesmart' | 'hotkey' | 'button';
export type KvmSwitchOutput = 'power' | 'reset';

export type KvmSwitchStatus = {
  enabled: boolean;
  kind: KvmSwitchKind;
  // tesmart
  address: string;
  addressPort: number;
  // hotkey: the key sequence of each channel (lib/kvm-keys.ts), "" for none
  keys: string[];
  keyHoldMs: number;
  keyPauseMs: number;
  // button: one that goes to the next channel (buttonOutput), or one for each channel (buttonOutputs, "" for none)
  buttonNext: boolean;
  buttonOutput: KvmSwitchOutput;
  buttonOutputs: (KvmSwitchOutput | '')[];
  buttonPressMs: number;
  buttonPauseMs: number;
  // a switch that never says where it is (keys, a button) is taken to have followed, and nobody is asked
  trusted: boolean;
  blind: boolean;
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
  // how many channels the switch has: 2, 4 or 8 for an XH-HK4401, 2 to 16 for the others
  channels: number;
  // stopped, offline (it cannot be reached), silent (nothing heard), online, ready (it never says anything)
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
  // whether the switch confirms a change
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
  // the board's outputs that can press a button, and why one cannot be used now
  outputs?: { output: KvmSwitchOutput; refused: string }[];
};

// name<n>: the name of channel n; color<n>: its colour ("" for the default); enabled<n>: whether it is
// offered; keys<n>: its key sequence; button<n>: the output of its button (n from 1).
type ChannelSettings = Partial<
  Record<`${'name' | 'color' | 'keys' | 'button'}${number}`, string> &
    Record<`enabled${number}`, boolean>
>;

export type KvmSwitchSettings = ChannelSettings & {
  enabled?: boolean;
  kind?: KvmSwitchKind;
  address?: string;
  addressPort?: number;
  keyHoldMs?: number;
  keyPauseMs?: number;
  buttonNext?: boolean;
  buttonOutput?: KvmSwitchOutput;
  buttonPressMs?: number;
  buttonPauseMs?: number;
  trusted?: boolean;
  device?: string;
  variant?: number;
  baud?: number;
  confirmTimeoutMs?: number;
  settleMinMs?: number;
  settleTimeoutMs?: number;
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

// A person says that channel is the computer on the screen, when the switch could not. id: the question that is
// answered (pendingId), 0 when nothing was asked (a blind switch whose own button was used).
export function confirmKvmChannel(channel: number, id: number) {
  return http.post<KvmSwitchStatus>('/api/kvm-switch/confirm', { channel, id });
}

export function setKvmSwitch(settings: KvmSwitchSettings) {
  return http.post<KvmSwitchStatus>('/api/kvm-switch/settings', settings);
}
