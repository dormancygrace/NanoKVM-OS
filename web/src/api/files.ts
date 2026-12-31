import { http } from '@/lib/http.ts';
import { getBaseUrl } from '@/lib/service.ts';

import type { UserDiskListing } from './storage.ts';

// The files of /data or of the memory card (admin). Paths are relative to
// the volume, "." for its root (server-cpp/src/storage/data_files.cpp).
const filesUrl = '/api/files';

export type Volume = 'data' | 'card';

// card: the board has a slot for a card besides the disk it runs from.
export function filesAvailable() {
  return http.get<{ available: boolean; card: boolean }>(filesUrl + '/available');
}

export type DataListing = UserDiskListing & { truncated: boolean };

// A volume, and for the card the sequence number it was shown with: the
// server answers "changed" when another card is in the slot.
export type Place = { volume: Volume; sequence?: string };

export function listFiles(place: Place, path: string, offset = 0) {
  return http.get<DataListing>(filesUrl, { ...place, path, offset });
}
export function uploadFile(
  place: Place,
  path: string,
  file: File,
  signal: AbortSignal,
  progress: (percent: number) => void
) {
  return http.post(filesUrl + '/upload', file, {
    params: { ...place, path },
    signal,
    timeout: 0,
    headers: { 'Content-Type': 'application/octet-stream' },
    onUploadProgress: ({ loaded, total }) =>
      progress(total ? Math.floor((loaded * 100) / total) : 0)
  });
}
// existsOk: an existing folder of that name is success (a folder upload).
export function makeDirectory(place: Place, path: string, existsOk = false) {
  return http.post(filesUrl + '/mkdir', null, {
    params: existsOk ? { ...place, path, existsOk: 1 } : { ...place, path }
  });
}
export function deleteFile(place: Place, path: string) {
  return http.post(filesUrl + '/delete', null, { params: { ...place, path } });
}
export function renameFile(place: Place, path: string, name: string) {
  return http.post(filesUrl + '/rename', null, { params: { ...place, path, name } });
}
export function fileDownloadUrl(place: Place, path: string) {
  return getBaseUrl('http') + filesUrl + '/download?' + new URLSearchParams({ ...place, path });
}

// Copying, moving and deleting run on the NanoKVM, one job at a time
// (server-cpp/src/storage/file_jobs.cpp).
export type FileOperation = 'copy' | 'move' | 'delete';
export type FileJob = {
  state: 'none' | 'running' | 'done' | 'canceled';
  id: number;
  operation: FileOperation;
  items: number;
  finished: number;
  failed: number;
  files: number;
  bytes: number;
  total: number;
  elapsed: number;
  current: string;
  problems: { path: string; reason: string }[];
};

export function getFileJob() {
  return http.get<FileJob>(filesUrl + '/job');
}
export function startFileJob(job: {
  operation: FileOperation;
  volume: Volume;
  paths: string[];
  folderVolume?: Volume;
  folder?: string;
  // Of the card, when it is one of the two places.
  sequence?: string;
}) {
  return http.post(filesUrl + '/job', job);
}
export function cancelFileJob() {
  return http.post(filesUrl + '/job/cancel');
}

// The memory card of a NanoKVM Pro that runs from its eMMC
// (server-cpp/src/storage/card.cpp).
export type MemoryCard = {
  slot: boolean;
  state:
    | 'none'
    | 'mounted'
    | 'ready'
    | 'ejected'
    | 'shared'
    | 'returning'
    | 'system'
    | 'unknown'
    | 'busy';
  sequence?: string;
  size?: number;
  readOnly?: boolean;
  model?: string;
  fileSystem?: string;
  // The virtual drive of a shared card, from 0.
  drive?: number;
};

export function getMemoryCard() {
  return http.get<MemoryCard>('/api/storage/card');
}
export function mountMemoryCard() {
  return http.post('/api/storage/card/mount');
}
export function ejectMemoryCard() {
  return http.post('/api/storage/card/eject');
}
// The whole card as a USB disk of the computer. sequence: the card that was
// shown. Taking it back can fail after the computer has let go of it: again.
export function shareMemoryCard(sequence: string) {
  return http.post('/api/storage/card/share', null, { params: { sequence } });
}
export function unshareMemoryCard(force = false) {
  return http.post('/api/storage/card/unshare', null, { params: force ? { force: 1 } : {} });
}
// Writing a disk image to the card (server-cpp/src/storage/card_image.cpp).
export type CardImageJob = {
  running: boolean;
  id: number;
  phase: 'download' | 'write' | 'verify' | '';
  name: string;
  bytes: number;
  total: number;
  elapsed: number;
  reason: string;
};
// The images in /data that can be written.
export function getCardImages() {
  return http.get<{ images: { path: string; size: number }[] }>('/api/storage/card/images');
}
export function getCardImageJob() {
  return http.get<CardImageJob>('/api/storage/card/image');
}
// path: an image in /data; without it the card image of the latest NanoKVM OS.
export function writeCardImage(sequence: string, path?: string) {
  return http.post<{ id: number }>('/api/storage/card/image', null, {
    params: path ? { sequence, path } : { sequence, release: 1 }
  });
}
export function cancelCardImage() {
  return http.post('/api/storage/card/image/cancel');
}
// Copies the NanoKVM makes to the card by itself
// (server-cpp/src/storage/card_copies.cpp).
export type CardCopies = {
  settings: boolean;
  every: 'day' | 'week';
  recordings: boolean;
  logs: boolean;
};
// password: whether one is set. Of the card in the slot, in seconds and 0 when
// not since the start: at, when something was last copied, and checked, when
// everything was last seen to be there. reason: why the last look failed.
export type CardCopiesStatus = CardCopies & {
  password: boolean;
  at: number;
  checked: number;
  reason: string;
};
export function getCardCopies() {
  return http.get<CardCopiesStatus>('/api/storage/card/copies');
}
// An empty password keeps the one that is set.
export function setCardCopies(copies: CardCopies & { password: string }) {
  return http.post<CardCopiesStatus>('/api/storage/card/copies', copies);
}
export function runCardCopies() {
  return http.post<CardCopiesStatus>('/api/storage/card/copies/run', null, { timeout: 0 });
}
// sequence: the card that was shown, so that another one is never formatted.
export function formatMemoryCard(sequence: string) {
  return http.post('/api/storage/card/format', null, { params: { sequence }, timeout: 0 });
}
