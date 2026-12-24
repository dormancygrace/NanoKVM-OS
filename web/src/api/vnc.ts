import { http } from '@/lib/http.ts';

// The VNC server (Settings > Remote access > VNC): off by default; the password is generated.
export type VncViewer = {
  address: string;
  picture: 'h264' | 'jpeg' | '';
  // It has the keyboard and the mouse.
  control: boolean;
  since: number;
};

export type VncSettings = {
  enabled: boolean;
  port: number;
  username: string;
  password: string;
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
  Pick<VncSettings, 'enabled' | 'port' | 'layout'> & { newPassword: boolean }
>;

export function getVnc() {
  return http.request<VncSettings>({ method: 'get', url: '/api/vnc' });
}

export function setVnc(change: VncChange) {
  return http.post<VncSettings>('/api/vnc', change);
}
