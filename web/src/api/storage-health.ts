import { http } from '@/lib/http.ts';

// The device's own disks (server-cpp/src/system/storage_health.cpp).
export type StorageDisk = {
  name: string;
  // Another card gets the same name, but not the same number.
  sequence: number;
  type: 'SD' | 'eMMC';
  model: string;
  // MM/YYYY
  date: string;
  size: number;
  system: boolean;
  // Whether there is a file system on it now that the speed test can write to.
  speed: boolean;
  // Of an eMMC: the used part of its life in steps of 10 %, 11 past it, of its
  // two kinds of memory; 0 when it does not say.
  life: [number, number];
  // Its spare blocks: 0 unknown, 1 enough, 2 80 % used, 3 90 % used.
  spare: number;
};
export type StorageJob = {
  running: boolean;
  id: number;
  kind: 'speed' | 'check' | '';
  disk: string;
  sequence: number;
  phase: 'write' | 'read' | '';
  done: number;
  total: number;
  elapsed: number;
  // bit/s
  write: number;
  read: number;
  bad: number;
  reason: string;
};

export function getStorageHealth() {
  return http.get<{ disks: StorageDisk[]; job: StorageJob }>('/api/system/storage');
}
// The disk that was shown, so that another card is never tested instead.
export function testStorage(kind: 'speed' | 'check', { name, sequence }: StorageDisk) {
  return http.post('/api/system/storage/' + kind, null, { params: { disk: name, sequence } });
}
export function cancelStorageTest() {
  return http.post('/api/system/storage/cancel');
}
