import { getCapabilities } from '@/api/hid.ts';
import { usbCompositionChangedEvent } from '@/api/virtual-device.ts';
import { client } from '@/lib/websocket.ts';

// What the applied USB profile lets this page send: the keyboard's largest key
// usage and whether media and system keys exist. The server pushes it to every
// connected page as the event hid-capabilities (on connect and whenever the
// profile changes, whoever changed it); a request refreshes it after this
// tab's own USB change. The latest answer wins: an older response is dropped.

export type AppliedCapabilities = {
  keyboard: boolean;
  keyboardMaxUsage: number;
  mediaKeys: boolean;
};

export const HID_CAPABILITIES_EVENT = 'hid-capabilities';

let current: AppliedCapabilities | null = null;
let generation = 0;
const listeners = new Set<() => void>();
let started = false;

export function parseCapabilities(value: unknown): AppliedCapabilities | null {
  if (!value || typeof value !== 'object') return null;
  const v = value as Record<string, unknown>;
  if (
    typeof v.keyboard !== 'boolean' ||
    typeof v.keyboardMaxUsage !== 'number' ||
    typeof v.mediaKeys !== 'boolean'
  ) {
    return null;
  }
  return { keyboard: v.keyboard, keyboardMaxUsage: v.keyboardMaxUsage, mediaKeys: v.mediaKeys };
}

function set(next: AppliedCapabilities) {
  current = next;
  listeners.forEach((listener) => listener());
}

function refresh() {
  const request = ++generation;
  getCapabilities()
    .then((rsp) => {
      if (request !== generation || rsp.code !== 0) return;
      const next = parseCapabilities(rsp.data);
      if (next) set(next);
    })
    .catch(() => {});
}

function onEvent(message: { data: unknown }) {
  if (typeof message.data !== 'string') return;
  try {
    const envelope = JSON.parse(message.data) as { data?: unknown };
    if (typeof envelope.data !== 'string') return;
    const next = parseCapabilities(JSON.parse(envelope.data));
    if (!next) return;
    // Newer than any request still running.
    generation++;
    set(next);
  } catch {
    // not ours
  }
}

function start() {
  if (started) return;
  started = true;
  client.on(HID_CAPABILITIES_EVENT, onEvent);
  window.addEventListener('nanokvm:usb-updated', refresh);
  window.addEventListener(usbCompositionChangedEvent, refresh);
  refresh();
}

export function subscribeCapabilities(listener: () => void): () => void {
  start();
  listeners.add(listener);
  return () => {
    listeners.delete(listener);
  };
}

export function getAppliedCapabilities(): AppliedCapabilities | null {
  return current;
}
