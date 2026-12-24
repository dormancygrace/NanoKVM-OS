// The viewer's part of the delay between the computer's picture and the one on
// this screen. The device's part comes from /api/stream/timing.
export type ViewerDelay = {
  // From the moment the device has the encoded picture until it is here.
  networkMs: number | null;
  decodeMs: number | null;
  // Waiting for its turn after decoding (smooth playback, the jitter buffer).
  displayMs: number | null;
  fps: number | null;
  rttMs: number | null;
  // WebRTC only: a Direct stream loses no packets, it gets late.
  lossPercent: number | null;
};

class Mean {
  private sum = 0;
  private count = 0;
  add(value: number) {
    this.sum += value;
    this.count++;
  }
  take(): number | null {
    const mean = this.count ? this.sum / this.count : null;
    this.sum = this.count = 0;
    return mean;
  }
}

const maxClockSamples = 10;
const maxPendingFrames = 256;

// The Direct stream. Its frames carry the device's clock; the answers to clock
// requests tell how that clock differs from this page's. The answer that came
// back fastest is the most exact one: it is off by half its round trip at most.
export class DelayMeter {
  private clock: { rttMs: number; offsetMs: number }[] = [];
  private frames = new Map<number, { received: number; decoded?: number }>();
  private network = new Mean();
  private decode = new Mean();
  private display = new Mean();
  private painted = 0;
  private since: number;

  constructor(now: number) {
    this.since = now;
  }

  // Another connection: the device's clock may have started again.
  reset() {
    this.clock = [];
    this.frames.clear();
  }

  // An answer to the clock request sent at sentAt; deviceUs is the device's clock.
  answer(sentAt: number, deviceUs: number, now: number) {
    const rttMs = now - sentAt;
    if (rttMs < 0) return;
    this.clock.push({ rttMs, offsetMs: deviceUs / 1000 - (sentAt + now) / 2 });
    if (this.clock.length > maxClockSamples) this.clock.shift();
  }

  received(timestampUs: number, now: number) {
    this.frames.set(timestampUs, { received: now });
    while (this.frames.size > maxPendingFrames)
      this.frames.delete(this.frames.keys().next().value!);
    const best = this.best();
    if (best) this.network.add(Math.max(0, now + best.offsetMs - timestampUs / 1000));
  }

  decoded(timestampUs: number, now: number) {
    const frame = this.frames.get(timestampUs);
    if (!frame) return;
    frame.decoded = now;
    this.decode.add(now - frame.received);
  }

  shown(timestampUs: number, now: number) {
    this.painted++;
    const frame = this.frames.get(timestampUs);
    if (frame?.decoded !== undefined) this.display.add(now - frame.decoded);
    this.frames.delete(timestampUs);
  }

  // The averages since the last call.
  take(now: number): ViewerDelay {
    const seconds = (now - this.since) / 1000;
    const fps = seconds > 0 ? this.painted / seconds : null;
    this.since = now;
    this.painted = 0;
    return {
      networkMs: this.network.take(),
      decodeMs: this.decode.take(),
      displayMs: this.display.take(),
      fps,
      rttMs: this.best()?.rttMs ?? null,
      lossPercent: null
    };
  }

  private best() {
    return this.clock.reduce<{ rttMs: number; offsetMs: number } | null>(
      (best, sample) => (best && best.rttMs <= sample.rttMs ? best : sample),
      null
    );
  }
}

// WebRTC: the browser's receiver statistics. Its network time is half a round
// trip: RTP carries no clock that the page can compare with its own.
export function webrtcDelay(
  now: {
    decodeMs: number | null;
    jitterBufferMs: number | null;
    decodedFps: number | null;
    rttMs: number | null;
    packetsLost: number | null;
    packetsReceived: number | null;
  },
  before: { packetsLost: number | null; packetsReceived: number | null } | null
): ViewerDelay {
  const lost = (now.packetsLost ?? 0) - (before?.packetsLost ?? 0);
  const received = (now.packetsReceived ?? 0) - (before?.packetsReceived ?? 0);
  return {
    networkMs: now.rttMs === null ? null : now.rttMs / 2,
    decodeMs: now.decodeMs,
    displayMs: now.jitterBufferMs,
    fps: now.decodedFps,
    rttMs: now.rttMs,
    // A packet counted as lost may still arrive: the count can go down.
    lossPercent:
      before && received > 0 ? (Math.max(0, lost) * 100) / (received + Math.max(0, lost)) : null
  };
}

export type DeviceTiming = {
  active: boolean;
  captureMs?: number | null;
  encodeMs?: number | null;
  fps: number;
  kbps: number;
};

export type Stage = 'capture' | 'encode' | 'network' | 'decode' | 'display';

// The stages in the order a picture goes through them; ms is null where the
// time is unknown. slowest is the one worth looking at.
export function delayStages(device: DeviceTiming | null, viewer: ViewerDelay | null) {
  const stages: { stage: Stage; ms: number | null }[] = [
    { stage: 'capture', ms: device?.captureMs ?? null },
    { stage: 'encode', ms: device?.encodeMs ?? null },
    { stage: 'network', ms: viewer?.networkMs ?? null },
    { stage: 'decode', ms: viewer?.decodeMs ?? null },
    { stage: 'display', ms: viewer?.displayMs ?? null }
  ];
  const known = stages.filter((s): s is { stage: Stage; ms: number } => s.ms !== null);
  const totalMs = known.length ? known.reduce((sum, s) => sum + s.ms, 0) : null;
  const slowest = known.length ? known.reduce((a, b) => (b.ms > a.ms ? b : a)).stage : null;
  return { stages, totalMs, slowest, complete: known.length === stages.length };
}
