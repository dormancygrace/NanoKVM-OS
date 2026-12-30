import { http } from '@/lib/http.ts';

// The eMMC of a NanoKVM Pro that runs from an SD card
// (server-cpp/src/system/emmc_install.cpp).
export type Emmc = {
  available: boolean;
  running?: boolean;
  phase?: '' | 'check' | 'root' | 'settings' | 'verify' | 'boot' | 'done' | 'failed';
  reason?: string;
  // Not while an installation runs, or when the eMMC cannot be read.
  system?: 'nanokvm' | 'stock' | 'none';
  // Whether something is where its /data belongs, readable or not.
  data?: boolean;
  size?: number;
};

export function getEmmc() {
  return http.get<Emmc>('/api/system/emmc');
}
export function installOnEmmc(wipe: boolean) {
  return http.post('/api/system/emmc/install', null, { params: wipe ? { wipe: 1 } : {} });
}
export function startFromEmmc() {
  return http.post('/api/system/emmc/start');
}
