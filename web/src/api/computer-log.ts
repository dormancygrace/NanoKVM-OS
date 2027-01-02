import { http } from '@/lib/http.ts';
import { getBaseUrl } from '@/lib/service.ts';

export type ComputerLogMode = 'off' | 'agent' | 'network' | 'both';

export type ComputerLogSettings = {
  mode: ComputerLogMode;
  // the least important level that is kept, 0 (emergency) to 7 (debug)
  level: number;
  port: number;
  // addresses and networks that may send
  senders: string[];
  // the computer over the USB network may send
  usb: boolean;
};

export type ComputerLogStatus = ComputerLogSettings & {
  listening: boolean;
  // why nothing is received although it is on
  error: string;
  counts: {
    received: number;
    unimportant: number;
    refused: number;
    refusedFrom: string;
    lastAt: number;
  };
  // old: it cannot read the log; limited: it may not read all of it
  agent: 'waiting' | 'old' | 'ok' | 'limited' | 'unavailable';
  addresses: { interface: string; address: string; mac: string }[];
};

export type ComputerLogEntry = {
  position: number;
  received: number;
  // -1: the sender did not say
  level: number;
  via: string;
  from: string;
  // the computer's own time, as it was sent
  time: string;
  host: string;
  source: string;
  // the event's number on Windows
  code: string;
  text: string;
  cut: boolean;
  // no text: so many messages were dropped here
  skipped: number;
};

export type ComputerLogPage = {
  // another one: the NanoKVM has started anew, and positions begin again
  log: string;
  begin: number;
  end: number;
  more: boolean;
  entries: ComputerLogEntry[];
};

export type ComputerLogQuery = {
  before?: number;
  after?: number;
  level?: number;
  source?: string;
  text?: string;
};

export function getComputerLog(params: ComputerLogQuery, signal?: AbortSignal) {
  return http.request<ComputerLogPage>({
    method: 'get',
    url: '/api/computer-log',
    params,
    signal,
    timeout: 15000
  });
}

// The whole log as a text file.
export const computerLogFile = () => `${getBaseUrl('http')}/api/computer-log/file`;

export function getComputerLogSettings() {
  return http.request<ComputerLogStatus>({
    method: 'get',
    url: '/api/computer-log/settings',
    timeout: 8000
  });
}

export function setComputerLogSettings(settings: ComputerLogSettings) {
  return http.post<ComputerLogStatus>('/api/computer-log/settings', settings);
}
