import type { ComputerAgent } from '@/lib/computer-agent.ts';
import { browserPollEnv, pollWhileVisible, type PollEnv } from '@/lib/visible-poll.ts';

// GET /api/vm/live-status: hdmi, gpio and usb have the payload of their own
// endpoint (vm/hdmi, vm/gpio, vm/device/virtual); input and audio exist only here.
// usb is null for non-administrators; gpio is null when the LEDs cannot be read.
export type LiveStatus = {
  recovery?: { active: boolean; crashes: number; retrying: boolean };
  hdmi: { enabled: boolean; viewerCount: number; signal: boolean; idleTimeout: number };
  gpio: { pwr: boolean; hdd: boolean } | null;
  input: unknown;
  hostOs?: unknown;
  // hdmiCard: the HDMI receiver captures audio (the Pro); hdmi: listening to
  // it is turned on; hdmiSignal: the computer sends audio over HDMI. Older
  // servers omit hdmiCard and hdmiSignal.
  audio: { audio: boolean; hdmi?: boolean; hdmiCard?: boolean; hdmiSignal?: boolean };
  usb: { disk?: boolean; mode?: string; webcam?: boolean } | null;
  // The host's buttons are pressed through ATX. A server from before this
  // field omits it.
  atx?: boolean;
  // The host's LEDs are read through ATX. A server from before the two
  // switches omits it: atx switched both there.
  atxLeds?: boolean;
  // The computer agent (JetKVM's IP-KVM OS Services) over USB. Older servers
  // omit it.
  agent?: ComputerAgent;
  // Unknown until a connected power LED can be read. Older servers omit it.
  powerOn?: boolean | null;
};

// status is null when the request failed. startedAt (performance.now() when
// the request was sent) lets a listener drop data older than its own change.
type LiveStatusListener = (status: LiveStatus | null, startedAt: number) => void;

const liveStatusInterval = 3000;

// One poll shared by every listener on the page instead of one per widget.
export function createLiveStatus(
  read: () => Promise<LiveStatus | null>,
  env: PollEnv = browserPollEnv,
  now: () => number = () => performance.now()
) {
  const listeners = new Set<LiveStatusListener>();
  let last: { status: LiveStatus | null; startedAt: number } | undefined;
  let inFlight: Promise<void> | undefined;
  let again = false;
  let stopPolling: (() => void) | undefined;

  async function run() {
    do {
      again = false;
      const startedAt = now();
      let status: LiveStatus | null;
      try {
        status = await read();
      } catch {
        status = null;
      }
      last = { status, startedAt };
      for (const listener of [...listeners]) listener(status, startedAt);
    } while (again);
    inFlight = undefined;
  }

  // force: the state just changed, so a request already on its way may be
  // stale; read once more after it.
  function refresh({ force = false } = {}) {
    if (inFlight) {
      if (force) again = true;
      return inFlight;
    }
    inFlight = run();
    return inFlight;
  }

  function subscribe(listener: LiveStatusListener) {
    listeners.add(listener);
    if (last) listener(last.status, last.startedAt);
    else void refresh();
    stopPolling ??= pollWhileVisible(() => void refresh(), liveStatusInterval, env);
    return () => {
      listeners.delete(listener);
      if (listeners.size === 0) {
        stopPolling?.();
        stopPolling = undefined;
        last = undefined;
      }
    };
  }

  return { subscribe, refresh };
}
