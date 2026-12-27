import { http } from '@/lib/http.ts';
import type { CertificateInfo } from '@/lib/tls-certificate.ts';

import { DOWNLOAD_TIMEOUT, SLOW_CALL_TIMEOUT } from './timeouts.ts';

// The server runs apk and the Tailscale CLI with limits of up to a minute or
// more; the default 60 s transport limit reported failures that were not.

// install tailscale
export function install() {
  return http.post('/api/extensions/tailscale/install', undefined, { timeout: DOWNLOAD_TIMEOUT });
}

// uninstall tailscale
// purge: also sign out and delete the login and settings.
export function uninstall(purge = false) {
  return http.post(
    '/api/extensions/tailscale/uninstall',
    { purge },
    {
      timeout: SLOW_CALL_TIMEOUT
    }
  );
}

// get tailscale status
export function getStatus() {
  return http.get<TailscaleStatus>('/api/extensions/tailscale/status');
}

// start tailscale
export function start() {
  return http.post('/api/extensions/tailscale/start', undefined, { timeout: SLOW_CALL_TIMEOUT });
}

// restart tailscale
export function restart() {
  return http.post('/api/extensions/tailscale/restart', undefined, { timeout: SLOW_CALL_TIMEOUT });
}

// stop tailscale
export function stop() {
  return http.post('/api/extensions/tailscale/stop', undefined, { timeout: SLOW_CALL_TIMEOUT });
}

// run tailscale up
export function up() {
  return http.post('/api/extensions/tailscale/up', undefined, { timeout: SLOW_CALL_TIMEOUT });
}

// run tailscale down
export function down() {
  return http.post('/api/extensions/tailscale/down', undefined, { timeout: SLOW_CALL_TIMEOUT });
}

// login tailscale
export function login() {
  return http.post<{ url: string }>('/api/extensions/tailscale/login', undefined, {
    timeout: SLOW_CALL_TIMEOUT
  });
}

// logout tailscale
export function logout() {
  return http.post('/api/extensions/tailscale/logout', undefined, { timeout: SLOW_CALL_TIMEOUT });
}

export type TailscaleState = 'notInstall' | 'notRunning' | 'notLogin' | 'stopped' | 'running';

export type TailscaleStatus = {
  state: TailscaleState;
  name: string;
  ip: string;
  account: string;
  busy?: boolean;
  // This page reaches the device over Tailscale, by address or MagicDNS name.
  thisConnection?: boolean;
};

// The HTTPS certificate for the device's Tailscale name.
export type TailscaleCertificate = {
  state: TailscaleState;
  // Empty unless Tailscale is connected to a tailnet with HTTPS certificates on.
  domain: string;
  certificate?: CertificateInfo;
  stored: boolean;
  running: boolean;
  // Why the last request or renewal failed.
  error?: string;
};

export function getCertificate() {
  return http.get<TailscaleCertificate>('/api/extensions/tailscale/certificate');
}

// Starts getting or renewing it; poll getCertificate for the result.
export function issueCertificate() {
  return http.post<TailscaleCertificate>('/api/extensions/tailscale/certificate', undefined, {
    timeout: SLOW_CALL_TIMEOUT
  });
}

export function removeCertificate() {
  return http.post<TailscaleCertificate>('/api/extensions/tailscale/certificate/remove');
}
