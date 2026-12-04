import { http } from '@/lib/http.ts';
import { getBaseUrl } from '@/lib/service.ts';

import type { UserDiskListing } from './storage.ts';

// The files of /data (admin). Paths are relative to /data, "." for /data
// itself.
const filesUrl = '/api/files';

export function filesAvailable() {
  return http.get<{ available: boolean }>(filesUrl + '/available');
}

export type DataListing = UserDiskListing & { truncated: boolean };

export function listFiles(path: string, offset = 0) {
  return http.get<DataListing>(filesUrl, { path, offset });
}
export function uploadFile(
  path: string,
  file: File,
  signal: AbortSignal,
  progress: (percent: number) => void
) {
  return http.post(filesUrl + '/upload', file, {
    params: { path },
    signal,
    timeout: 0,
    headers: { 'Content-Type': 'application/octet-stream' },
    onUploadProgress: ({ loaded, total }) =>
      progress(total ? Math.floor((loaded * 100) / total) : 0)
  });
}
// existsOk: an existing folder of that name is success (a folder upload).
export function makeDirectory(path: string, existsOk = false) {
  return http.post(filesUrl + '/mkdir', null, {
    params: existsOk ? { path, existsOk: 1 } : { path }
  });
}
export function deleteFile(path: string) {
  return http.post(filesUrl + '/delete', null, { params: { path } });
}
export function fileDownloadUrl(path: string) {
  return getBaseUrl('http') + filesUrl + '/download?' + new URLSearchParams({ path });
}
