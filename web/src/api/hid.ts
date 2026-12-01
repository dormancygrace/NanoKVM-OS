import { http } from '@/lib/http.ts';
import { inputLeaseHeaders } from '@/lib/input-lease.ts';

// paste
// speed: 'normal', or 'slow' for what drops keys typed fast (a firmware
// setup); a slow paste may take longer than the usual request.
export function paste(content: string, langue: string, speed: 'normal' | 'slow' = 'normal') {
  return http.post(
    '/api/hid/paste',
    { content, langue, speed },
    {
      timeout: 70 * 1000,
      headers: inputLeaseHeaders(),
      // Pasted text is often a password typed into the host.
      sensitive: true
    }
  );
}

// press a fixed key sequence on the host: Ctrl+Alt+Del, one SysRq key, REISUB
export function sendKeySequence(
  sequence: 'ctrl-alt-del' | 'sysrq' | 'reisub',
  options: { key?: string; delayMs?: number } = {}
) {
  return http.post<{ sequence: string; durationMs: number }>(
    '/api/hid/sequence',
    { sequence, ...options },
    { headers: inputLeaseHeaders() }
  );
}

// press one media or system key on the host (KeyboardEvent.code names:
// MediaPlayPause, AudioVolumeUp, ..., Power, Sleep, WakeUp)
export function pressMediaKey(key: string) {
  return http.post('/api/hid/media', { key }, { headers: inputLeaseHeaders() });
}

// what the USB profile can send: the keyboard's largest key usage, and whether
// the media and system keys exist (not in the HID-only compatibility profile)
export type HidCapabilities = {
  keyboard: boolean;
  keyboardMaxUsage: number;
  mediaKeys: boolean;
  // The boot keyboard's HID protocol: boot (selected by the host, usually
  // firmware), report (the default; usually an operating system), '': unknown
  keyboardProtocol: '' | 'boot' | 'report';
};
export function getCapabilities() {
  return http.get<HidCapabilities>('/api/hid/capabilities');
}

// the running key sequence (REISUB goes on after its request) and the last result
export function getKeySequenceStatus() {
  return http.get('/api/hid/sequence');
}

// reset hid
export function reset() {
  return http.post('/api/hid/reset');
}

// get remote keyboard lock LED status
export function getKeyboardLedStatus() {
  return http.get('/api/hid/leds');
}

// get shortcuts
export function getShortcuts() {
  return http.get<{ shortcuts: Shortcut[] }>('/api/hid/shortcuts');
}

// add shortcut
export function addShortcut(keys: ShortcutKey[]) {
  const data = {
    keys
  };
  return http.post('/api/hid/shortcut', data);
}

// delete shortcut
export function deleteShortcut(id: string) {
  const data = {
    id
  };
  return http.delete('/api/hid/shortcut', data);
}

// get shortcut leader key
export function getLeaderKey() {
  return http.get<{ key: string }>('/api/hid/shortcut/leader-key');
}

// set shortcut leader key
export function setLeaderKey(key: string) {
  return http.post('/api/hid/shortcut/leader-key', { key });
}

type ShortcutKey = { label: string; code: string };
type Shortcut = { id: string; keys: ShortcutKey[] };
