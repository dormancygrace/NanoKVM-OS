import { http } from '@/lib/http';

export type PackageUpdate = { name: string; installed: string; available: string };

// The last look at the NanoKVM OS repository (server-cpp/src/osupdate/notice.cpp).
export type UpdateNotice = {
  enabled: boolean;
  state: 'never' | 'checking' | 'ok' | 'failed' | 'unavailable';
  checkedAt?: number;
  attemptAt?: number;
  message?: string;
  updates: PackageUpdate[];
};

export type Component = { name: string; installed: string; available?: string };

export type Components = {
  packages: Component[];
  alpine: string;
  kernel: string;
  bootKernel: string;
};

// An installed update that is undone by a restart until it is kept
// (server-cpp/src/osupdate/trial.cpp).
export type UpdateTrial = {
  enabled: boolean;
  // Why updates cannot run on trial on this device; empty when they can.
  unavailable: '' | 'unsupported' | 'watchdog' | 'space';
  state: 'none' | 'applying' | 'waiting' | 'keeping' | 'undoing';
  // Seconds left to keep the update.
  remaining: number;
  last: '' | 'kept' | 'undone';
  lastId: string;
  bootFilesFailed: boolean;
  // The release of a new kernel that did not work; the previous one runs.
  failedKernel: string;
  // Undoing an update leaves the settings as they are.
  settingsStay: boolean;
};

export const getUpdateTrial = () =>
  http.request<UpdateTrial>({ method: 'get', url: '/api/os/update/trial', timeout: 10000 });

export const setUpdateTrialEnabled = (enabled: boolean) =>
  http.request<null>({ method: 'put', url: '/api/os/update/trial', data: { enabled } });

export const endUpdateTrial = (keep: boolean) =>
  http.post<null>(`/api/os/update/trial/${keep ? 'keep' : 'undo'}`);

export const getUpdateNotice = () =>
  http.request<UpdateNotice>({ method: 'get', url: '/api/os/update/notice', timeout: 10000 });

export const setUpdateNoticeEnabled = (enabled: boolean) =>
  http.request<null>({ method: 'put', url: '/api/os/update/notice', data: { enabled } });

export const availableUpdates = (notice: UpdateNotice | null | undefined) =>
  notice?.enabled ? notice.updates : [];

export function installOfflineUpdate(file: File, onProgress: (percent: number) => void) {
  return http.post<null>('/api/os/update/offline', file, {
    headers: { 'Content-Type': 'application/octet-stream' },
    timeout: 0,
    onUploadProgress: ({ loaded }) =>
      onProgress(Math.min(100, Math.floor((loaded * 100) / file.size)))
  });
}
