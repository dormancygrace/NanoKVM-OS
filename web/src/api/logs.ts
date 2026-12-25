import { http } from '@/lib/http.ts';

export type LogSource = 'system' | 'kernel' | 'application';
export type LogBoot = 'current' | 'previous' | 'older';
export type LogBootInfo = { id: LogBoot; startedAt: number; savedAt: number };
export type LogSnapshot = {
  source: LogSource;
  archiveAvailable: boolean;
  boot: LogBoot;
  state: 'ready' | 'empty' | 'unavailable';
  content: string;
  lines: number;
  truncated: boolean;
  collectedAt: number;
};

export function getLogs(source: LogSource, boot: LogBoot, signal: AbortSignal) {
  return http.request<LogSnapshot>({
    method: 'get',
    url: '/api/vm/logs',
    params: { source, boot },
    signal,
    timeout: 10000
  });
}

export function getLogBoots(signal: AbortSignal) {
  return http.request<{ boots: LogBootInfo[]; archiveAvailable: boolean }>({
    method: 'get',
    url: '/api/vm/logs/boots',
    signal,
    timeout: 10000
  });
}

// Whether, and when, the logs in memory are saved to the device's storage.
export type LogSaving = {
  enabled: boolean;
  by: 'minutes' | 'size';
  minutes: number;
  kib: number;
};
export type LogSavingStatus = LogSaving & { failed: boolean };

export function getLogSaving() {
  return http.get<LogSavingStatus>('/api/vm/logs/saving');
}

export function setLogSaving(saving: LogSaving) {
  return http.post<LogSavingStatus>('/api/vm/logs/saving', saving);
}
