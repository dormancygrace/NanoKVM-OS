import { http } from '@/lib/http.ts';

// The VNC server (Settings > Remote access > VNC): off by default; the password is generated.
export type VncViewer = {
  address: string;
  encrypted: boolean;
  picture: 'h264' | 'jpeg' | '';
  // It has the keyboard and the mouse.
  control: boolean;
  since: number;
};

export type VncSettings = {
  enabled: boolean;
  port: number;
  password: string;
  // Viewers without TLS may sign in.
  unencrypted: boolean;
  // The computer's keyboard layout, for viewers that send characters.
  layout: string;
  layouts: string[];
  running: boolean;
  error: string;
  // Why the last viewer that could not be served left.
  problem: '' | 'encryption' | 'encoding' | 'resize';
  problemAddress: string;
  viewers: VncViewer[];
};

export type VncChange = Partial<
  Pick<VncSettings, 'enabled' | 'port' | 'unencrypted' | 'layout'> & { newPassword: boolean }
>;

export function getVnc() {
  return http.request<VncSettings>({ method: 'get', url: '/api/vnc' });
}

export function setVnc(change: VncChange) {
  return http.post<VncSettings>('/api/vnc', change);
}
