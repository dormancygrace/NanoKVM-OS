import { http } from '@/lib/http.ts';

// Which serial ports exist, and who has each one (a port has one user).
export type SerialPort = {
  device: string;
  present: boolean;
  owner: string;
  hold: string;
  external: string;
};

export type HidBackendName = 'gadget' | 'ch9329';

export type HidBackendStatus = {
  backend: HidBackendName;
  device: string;
  baud: number;
  address: number;
  keyboardMaxUsage: number;
  responseTimeoutMs: number;
  // stopped, connecting, ready, recovering, offline (ready for the USB gadget)
  state: string;
  lastError: string;
  chip: {
    known: boolean;
    version: string;
    usbConnected: boolean;
    acknowledged: number;
    rejected: number;
    uncertain: number;
    notSent: number;
    reconnects: number;
    roundTripUs: number;
  } | null;
  capabilities: {
    backend: string;
    keyboard: boolean;
    relative: boolean;
    absolute: boolean;
    buttons: number;
    wheel: boolean;
    pan: boolean;
    leds: boolean;
    mediaKeys?: boolean;
  };
  bauds: number[];
  ports: SerialPort[];
};

export type HidBackendSettings = {
  backend: HidBackendName;
  device?: string;
  baud?: number;
  address?: number;
  keyboardMaxUsage?: number;
  responseTimeoutMs?: number;
  // switch although what is held down on the current transport cannot be released
  force?: boolean;
};

export function getHidBackend() {
  return http.get<HidBackendStatus>('/api/hid/backend');
}

export function setHidBackend(settings: HidBackendSettings) {
  return http.post<HidBackendStatus>('/api/hid/backend', settings);
}

// Every serial port and its owner (administrators).
export function getSerialPorts() {
  return http.get<{ ports: SerialPort[] }>('/api/serial/ports');
}
