import { useSyncExternalStore } from 'react';

import type { HostSensorsStatus } from '@/lib/host-sensors.ts';
import { http } from '@/lib/http.ts';
import { pollWhileVisible } from '@/lib/visible-poll.ts';

// The computer's last report for the pages that only show it (the overview):
// what the computer is and its readings. One reader serves every part of the
// page that asks: it starts with the first and stops with the last.
export type HostSensorsView = {
  // undefined: not known yet
  state?: HostSensorsStatus;
  // the last request got no answer: what is shown is old
  lost: boolean;
};

// While the reports arrive they are asked for every few seconds; while the
// feature is off, rarely: it may be switched on in another window.
const interval = 5000;
const offEvery = 12;

let view: HostSensorsView = { lost: false };
const listeners = new Set<() => void>();
let stop: (() => void) | undefined;
let pending = false;
let skipped = 0;

const publish = (next: HostSensorsView) => {
  view = next;
  for (const listener of listeners) listener();
};

async function read() {
  if (pending) return;
  pending = true;
  try {
    const rsp = await http.request<HostSensorsStatus>({
      method: 'get',
      url: '/api/vm/host-sensors',
      timeout: 8000
    });
    if (rsp.code === 0) publish({ state: rsp.data, lost: false });
    else publish({ state: view.state, lost: true });
  } catch {
    // The last answer stays, marked as old.
    publish({ state: view.state, lost: true });
  } finally {
    pending = false;
  }
}

function tick() {
  if (view.state?.mode === 'off' && ++skipped < offEvery) return;
  skipped = 0;
  void read();
}

function subscribe(listener: () => void) {
  listeners.add(listener);
  if (!stop) {
    skipped = 0;
    void read();
    stop = pollWhileVisible(tick, interval);
  }
  return () => {
    listeners.delete(listener);
    if (listeners.size === 0 && stop) {
      stop();
      stop = undefined;
    }
  };
}

const nothing: HostSensorsView = { lost: false };
const noSubscription = () => () => {};

// wanted: false where there is nothing to ask for (a viewer is not given the
// readings) or no need to.
export const useHostSensors = (wanted = true): HostSensorsView =>
  useSyncExternalStore(wanted ? subscribe : noSubscription, () => (wanted ? view : nothing));

// Whether the computer's agent reports now: its last report has not gone old.
export const hostReports = ({ state, lost }: HostSensorsView) =>
  !!state && state.mode !== 'off' && !!state.status.report && !state.status.stale && !lost;
