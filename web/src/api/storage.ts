import { http } from '@/lib/http.ts';
import { getBaseUrl } from '@/lib/service.ts';

const driveUrl = (path: string, drive: number) => `${path}?drive=${drive}`;

// get image list
export function getImages() {
  return http.get<{ files: string[]; sizes?: Record<string, number> }>('/api/storage/image');
}

// get mounted image
export function getMountedImage(drive = 0) {
  return http.get<{ file: string; drives: string[] }>(
    driveUrl('/api/storage/image/mounted', drive)
  );
}

// mount/unmount image
export function mountImage(file?: string, cdrom?: boolean, force = false, drive = 0) {
  const data = {
    file: file ? file : '',
    cdrom: cdrom,
    force
  };
  return http.post(driveUrl('/api/storage/image/mount', drive), data);
}

// get CD-ROM flag
export function getCdRom(drive = 0) {
  return http.get<{ cdrom: number }>(driveUrl('/api/storage/cdrom', drive));
}

export function deleteImage(file: string) {
  const data = {
    file
  };
  return http.post('/api/storage/image/delete', data);
}

// The writable FAT32 user disk (a third LUN of the virtual storage).
export function getUserDisk() {
  return http.get<UserDiskStatus>('/api/storage/user-disk');
}
export function createUserDisk(sizeMiB: number) {
  return http.post<UserDiskStatus>('/api/storage/user-disk/create', { sizeMiB });
}
export function deleteUserDisk() {
  return http.post<UserDiskStatus>('/api/storage/user-disk/delete');
}

// Network boot: the official iPXE image on the virtual disk loads the
// netboot.xyz menus over USB internet sharing.
export type NetbootStatus = {
  enabled: boolean;
  secureBoot: boolean;
  ipxe: string;
  netbootxyz: string;
  checkedAt: string;
  menu?: string;
  menuFetches: number;
  lastFetch?: number;
  usbNetwork: boolean;
  virtualDisk: boolean;
  usbInternet: { enabled: boolean; state: string; uplink?: string };
  browserMedia: boolean;
};
// Downloads of the iPXE images (about 13 MB) can take minutes on Wi-Fi.
const netbootTimeout = 11 * 60 * 1000;
export function getNetboot(drive = 0) {
  return http.get<NetbootStatus>(driveUrl('/api/storage/netboot', drive));
}
export function updateNetboot(drive = 0) {
  return http.post<NetbootStatus>(driveUrl('/api/storage/netboot/update', drive), undefined, {
    timeout: netbootTimeout
  });
}
export function enableNetboot(secureBoot: boolean, drive = 0) {
  return http.post<NetbootStatus>(
    driveUrl('/api/storage/netboot/enable', drive),
    { secureBoot },
    { timeout: netbootTimeout }
  );
}
export function disableNetboot(drive = 0) {
  return http.post<NetbootStatus>(driveUrl('/api/storage/netboot/disable', drive));
}

export type RemoteMediaStatus = {
  connected: boolean;
  source?: '' | 'browser' | 'http' | 'smb';
  mounted?: boolean;
  name?: string;
  size?: number;
  readBytes?: number;
  error?: string;
};
export function connectHTTPImage(
  options: { url: string; username: string; password: string },
  drive = 0
) {
  return http.post(driveUrl('/api/storage/remote/http', drive), options, { sensitive: true });
}
export function connectSMBImage(
  options: {
    url: string;
    username: string;
    password: string;
    domain: string;
  },
  drive = 0
) {
  return http.post(driveUrl('/api/storage/remote/smb', drive), options, { sensitive: true });
}

export function getRemoteMedia(drive = 0) {
  return http.get<RemoteMediaStatus>(driveUrl('/api/storage/remote', drive));
}
export function disconnectRemoteMedia(drive = 0) {
  return http.post(driveUrl('/api/storage/remote/disconnect', drive));
}

// Paths are relative to the dedicated FAT32 user disk, never the SD data root.
const userFilesUrl = '/api/storage/user-disk/files';
export type UserDiskEntry = {
  name: string;
  directory: boolean;
  size: number;
  modifiedAt: string;
};
export type UserDiskListing = {
  path: string;
  entries: UserDiskEntry[];
  offset: number;
  next: boolean;
  free: number;
  total: number;
};
export function listUserDiskFiles(path: string, offset = 0) {
  return http.get<UserDiskListing>(userFilesUrl, { path, offset });
}
export function uploadUserDiskFile(
  path: string,
  file: File,
  signal: AbortSignal,
  progress: (percent: number) => void
) {
  return http.post(userFilesUrl + '/upload', file, {
    params: { path },
    signal,
    timeout: 0,
    headers: { 'Content-Type': 'application/octet-stream' },
    onUploadProgress: ({ loaded, total }) =>
      progress(total ? Math.floor((loaded * 100) / total) : 0)
  });
}
// existsOk: an existing folder of that name is success (a folder upload).
export function makeUserDiskDirectory(path: string, existsOk = false) {
  return http.post(userFilesUrl + '/mkdir', null, {
    params: existsOk ? { path, existsOk: 1 } : { path }
  });
}
export function deleteUserDiskFile(path: string) {
  return http.post(userFilesUrl + '/delete', null, { params: { path } });
}
export function userDiskDownloadUrl(path: string) {
  return getBaseUrl('http') + userFilesUrl + '/download?' + new URLSearchParams({ path });
}

type UserDiskStatus = {
  file: string;
  label: string;
  sizes: number[];
  exists: boolean;
  sizeMiB?: number;
  modifiedAt?: string;
  enabled: boolean;
  attached: boolean;
};
