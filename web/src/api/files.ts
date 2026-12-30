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

export function listFiles(volume: Volume, path: string, offset = 0) {
  return http.get<DataListing>(filesUrl, { volume, path, offset });
}
export function uploadFile(
  volume: Volume,
  path: string,
  file: File,
  signal: AbortSignal,
  progress: (percent: number) => void
) {
  return http.post(filesUrl + '/upload', file, {
    params: { volume, path },
    signal,
    timeout: 0,
    headers: { 'Content-Type': 'application/octet-stream' },
    onUploadProgress: ({ loaded, total }) =>
      progress(total ? Math.floor((loaded * 100) / total) : 0)
  });
}
// existsOk: an existing folder of that name is success (a folder upload).
export function makeDirectory(volume: Volume, path: string, existsOk = false) {
  return http.post(filesUrl + '/mkdir', null, {
    params: existsOk ? { volume, path, existsOk: 1 } : { volume, path }
  });
}
export function deleteFile(volume: Volume, path: string) {
  return http.post(filesUrl + '/delete', null, { params: { volume, path } });
}
export function renameFile(volume: Volume, path: string, name: string) {
  return http.post(filesUrl + '/rename', null, { params: { volume, path, name } });
}
export function fileDownloadUrl(volume: Volume, path: string) {
  return getBaseUrl('http') + filesUrl + '/download?' + new URLSearchParams({ volume, path });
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
  state: 'none' | 'mounted' | 'ready' | 'ejected' | 'shared' | 'system' | 'unknown' | 'busy';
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
// The whole card as a USB disk of the computer.
export function shareMemoryCard() {
  return http.post('/api/storage/card/share');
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
  return http.post('/api/storage/card/image', null, {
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
// password: whether one is set; at: when everything was last on the card, in
// seconds, 0 when not since the start; reason: why the last look failed.
export type CardCopiesStatus = CardCopies & { password: boolean; at: number; reason: string };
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
