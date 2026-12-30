import { http } from '@/lib/http.ts';
import { getBaseUrl } from '@/lib/service.ts';

const driveUrl = (path: string, drive: number) => `${path}?drive=${drive}`;

// get image list
export function getImages() {
  // card: the sequence number of the memory card some of them are on.
  return http.get<{ files: string[]; sizes?: Record<string, number>; card?: string }>(
    '/api/storage/image'
  );
}

export type MountedImages = {
  presented?: boolean;
  file: string;
  driveCount: number;
  drives: string[];
  available: boolean[];
  cdroms: (number | undefined)[];
  remoteAvailable: boolean[];
  errors: string[];
};

type MountedImagesResponse = Partial<MountedImages> & { file: string };

// Older servers ignore the drive query. Only a complete advertised contract
// permits extra drives; the legacy response always describes Drive 1 alone.
async function readMountedImages(url: string) {
  const rsp = await http.get<MountedImagesResponse>(url);
  const data = rsp.data;
  const arrayOf = (value: unknown, kind: string): boolean =>
    Array.isArray(value) && value.length === 4 && value.every((item) => typeof item === kind);
  const multiple =
    data?.driveCount === 4 &&
    arrayOf(data.drives, 'string') &&
    arrayOf(data.available, 'boolean') &&
    arrayOf(data.cdroms, 'number') &&
    arrayOf(data.remoteAvailable, 'boolean') &&
    arrayOf(data.errors, 'string');
  const file = typeof data?.file === 'string' ? data.file : '';
  const normalized: MountedImages = multiple
    ? (data as MountedImages)
    : {
        file,
        driveCount: 1,
        drives: [file],
        available: [true],
        cdroms: [undefined],
        remoteAvailable: [true],
        errors: ['']
      };
  return { ...rsp, data: normalized };
}

// The requested-drive read preserves that drive's errors; the aggregate read
// keeps a bad peer visible without preventing use of healthy drives.
export const getMountedImage = (drive = 0) =>
  readMountedImages(driveUrl('/api/storage/image/mounted', drive));
export const getMountedImages = () => readMountedImages('/api/storage/image/mounted?all=1');

export function createImageDriveRefresher(
  publish: (status: MountedImages) => void,
  failed: (error: unknown) => void
) {
  let active: Promise<void> | undefined;
  let generation = 0;
  async function drain() {
    try {
      for (;;) {
        const started = generation;
        try {
          const rsp = await getMountedImages();
          if (started !== generation) continue;
          if (rsp.code !== 0) throw rsp;
          publish(rsp.data);
        } catch (error) {
          if (started !== generation) continue;
          failed(error);
        }
        if (started === generation) return;
      }
    } finally {
      active = undefined;
    }
  }
  return () => {
    generation++;
    active ??= drain();
    return active;
  };
}

export async function requireImageDrive(
  drive: number,
  options: { remote?: boolean; connect?: boolean } = {}
) {
  if (!Number.isInteger(drive) || drive < 0 || drive > 3) throw new Error('Invalid drive');
  if (drive === 0 && !options.remote) return;
  // Check again before each mutation, including the browser WebSocket. This
  // also protects a page left open while its server is downgraded or replaced.
  const rsp = await getMountedImage(drive);
  if (rsp.code !== 0) throw rsp;
  if (drive >= rsp.data.driveCount)
    throw new Error('This server does not support the selected drive');
  if (options.connect && rsp.data.presented === false)
    throw new Error('Enable USB storage before mounting an image');
  if (options.connect && !rsp.data.available[drive])
    throw new Error(`Add Drive ${drive + 1} in the Images menu first`);
  if (options.remote && !rsp.data.remoteAvailable[drive])
    throw new Error('Reboot NanoKVM to enable remote media in this drive');
}

// mount/unmount image
// sequence: the card the list came with, for an image on it.
export async function mountImage(
  file?: string,
  cdrom?: boolean,
  force = false,
  drive = 0,
  sequence?: string
) {
  await requireImageDrive(drive, { connect: !!file });
  const data = {
    file: file ? file : '',
    cdrom: cdrom,
    force
  };
  return http.post(driveUrl('/api/storage/image/mount', drive), data, { params: { sequence } });
}

// get CD-ROM flag
export function getCdRom(drive = 0) {
  return http.get<{ cdrom: number }>(driveUrl('/api/storage/cdrom', drive));
}

export function deleteImage(file: string, sequence?: string) {
  const data = {
    file
  };
  return http.post('/api/storage/image/delete', data, { params: { sequence } });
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
export async function updateNetboot(drive = 0) {
  await requireImageDrive(drive);
  return http.post<NetbootStatus>(driveUrl('/api/storage/netboot/update', drive), undefined, {
    timeout: netbootTimeout
  });
}
export async function enableNetboot(secureBoot: boolean, drive = 0) {
  await requireImageDrive(drive, { connect: true });
  return http.post<NetbootStatus>(
    driveUrl('/api/storage/netboot/enable', drive),
    { secureBoot },
    { timeout: netbootTimeout }
  );
}
export async function disableNetboot(drive = 0) {
  await requireImageDrive(drive);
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
export async function connectHTTPImage(
  options: { url: string; username: string; password: string },
  drive = 0
) {
  await requireImageDrive(drive, { remote: true, connect: true });
  return http.post(driveUrl('/api/storage/remote/http', drive), options, { sensitive: true });
}
export async function connectSMBImage(
  options: {
    url: string;
    username: string;
    password: string;
    domain: string;
  },
  drive = 0
) {
  await requireImageDrive(drive, { remote: true, connect: true });
  return http.post(driveUrl('/api/storage/remote/smb', drive), options, { sensitive: true });
}

export function getRemoteMedia(drive = 0) {
  return http.get<RemoteMediaStatus>(driveUrl('/api/storage/remote', drive));
}
export async function disconnectRemoteMedia(drive = 0) {
  await requireImageDrive(drive);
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
