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
