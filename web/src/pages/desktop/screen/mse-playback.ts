import type { ViewerDelay } from './delay-meter.ts';
import type { MuxedPicture } from './h265-mp4.ts';
import { LiveEdge } from './live-edge.ts';

type Item = { start: true } | { start?: false; picture: MuxedPicture; timestamp: number };

type Events = {
  // The buffer took the picture with this timestamp.
  buffered: (timestamp: number) => void;
  // The buffer starts anew: the stream must begin with a key frame.
  restart: () => void;
  requestKeyframe: () => void;
  failed: () => void;
};

// Playing for this long clears the count of failures.
const healthyAfter = 5_000;
const maxFailures = 3;

// Plays MP4 fragments in a video element as they come and keeps it close to
// the newest one.
export class MsePlayback {
  private readonly video: HTMLVideoElement;
  private readonly events: Events;
  private source: MediaSource | null = null;
  private buffer: SourceBuffer | null = null;
  private objectUrl = '';
  private mime = '';
  private queue: Item[] = [];
  private appending: { timestamp: number; key: number | null; seconds: number } | null = null;
  // Pictures of the stream before a restart are still on their way.
  private waitingForStart = true;
  private edge = new LiveEdge();
  private failures = 0;
  private openedAt = 0;
  private lag = { sum: 0, count: 0 };
  private shown = { frames: 0, at: performance.now() };
  private readonly onError = () => this.fail(this.video.error?.message ?? 'video error');

  constructor(video: HTMLVideoElement, events: Events) {
    this.video = video;
    this.events = events;
    video.addEventListener('error', this.onError);
    this.open();
  }

  // The worker begins a stream: its first picture is a key frame.
  start() {
    this.waitingForStart = false;
    this.queue = [{ start: true }];
    this.pump();
  }

  add(picture: MuxedPicture, timestamp: number) {
    if (this.waitingForStart) return;
    this.queue.push({ picture, timestamp });
    this.pump();
  }

  // The time in the buffer and the pictures shown since the last call. The
  // element does not tell how long decoding takes.
  measure(): Pick<ViewerDelay, 'displayMs' | 'fps'> {
    const now = performance.now();
    const quality = this.video.getVideoPlaybackQuality?.();
    const frames = quality ? quality.totalVideoFrames - quality.droppedVideoFrames : 0;
    const seconds = (now - this.shown.at) / 1000;
    const fps =
      quality && seconds > 0 && frames >= this.shown.frames
        ? (frames - this.shown.frames) / seconds
        : null;
    const displayMs = this.lag.count ? (this.lag.sum / this.lag.count) * 1000 : null;
    this.shown = { frames, at: now };
    this.lag = { sum: 0, count: 0 };
    return { displayMs, fps };
  }

  dispose() {
    this.video.removeEventListener('error', this.onError);
    this.close();
    this.video.removeAttribute('src');
    this.video.load();
  }

  private open() {
    const source = new MediaSource();
    this.source = source;
    this.edge = new LiveEdge();
    this.openedAt = performance.now();
    source.addEventListener('sourceopen', () => this.source === source && this.pump(), {
      once: true
    });
    this.objectUrl = URL.createObjectURL(source);
    this.video.src = this.objectUrl;
  }

  private close() {
    this.source = null;
    this.buffer = null;
    this.mime = '';
    this.queue = [];
    this.appending = null;
    this.waitingForStart = true;
    URL.revokeObjectURL(this.objectUrl);
  }

  private fail(reason: unknown) {
    if (!this.source) return;
    console.error('H.265 playback failed:', reason);
    if (performance.now() - this.openedAt > healthyAfter) this.failures = 0;
    this.close();
    if (++this.failures >= maxFailures) {
      this.events.failed();
      return;
    }
    this.open();
    this.events.restart();
  }

  private pump() {
    if (this.source?.readyState !== 'open' || this.buffer?.updating || this.appending) return;
    const item = this.queue[0];
    if (!item) return;
    try {
      if (item.start) {
        // Goes on where the buffer ends, so the video plays over the seam.
        const ranges = this.buffer?.buffered;
        if (this.buffer && ranges?.length)
          this.buffer.timestampOffset = ranges.end(ranges.length - 1);
        this.queue.shift();
        this.pump();
        return;
      }
      const { picture, timestamp } = item;
      if (picture.init) {
        const { mime, data } = picture.init;
        if (!this.buffer) this.buffer = this.createBuffer(mime);
        else if (mime !== this.mime) this.buffer.changeType(mime);
        this.mime = mime;
        picture.init = undefined;
        this.buffer.appendBuffer(data as BufferSource);
        return;
      }
      if (!this.buffer) throw new Error('a picture without its parameters');
      this.queue.shift();
      this.appending = {
        timestamp,
        key: picture.key ? picture.start + this.buffer.timestampOffset : null,
        seconds: picture.end - picture.start
      };
      this.buffer.appendBuffer(picture.data as BufferSource);
    } catch (error) {
      this.fail(error);
    }
  }

  private createBuffer(mime: string) {
    const buffer = this.source!.addSourceBuffer(mime);
    buffer.mode = 'segments';
    buffer.addEventListener('updateend', () => {
      if (this.buffer !== buffer) return;
      const { appending } = this;
      this.appending = null;
      if (appending) {
        if (appending.key !== null) this.edge.key(appending.key);
        this.events.buffered(appending.timestamp);
        this.follow(buffer, appending.seconds);
      }
      this.pump();
    });
    return buffer;
  }

  private follow(buffer: SourceBuffer, seconds: number) {
    const { video } = this;
    const ranges = video.buffered;
    if (!ranges.length || video.readyState < HTMLMediaElement.HAVE_METADATA) return;
    if (video.paused)
      video.play().catch(() => {
        // A new source interrupts it; the next picture tries again.
      });
    const end = ranges.end(ranges.length - 1);
    this.lag.sum += Math.max(0, end - video.currentTime);
    this.lag.count++;
    const action = this.edge.follow(video.currentTime, end, seconds, performance.now());
    if (action.seekTo !== undefined) video.currentTime = action.seekTo;
    if (video.playbackRate !== action.rate) video.playbackRate = action.rate;
    if (action.requestKeyframe) this.events.requestKeyframe();
    const trim = this.edge.trim(video.currentTime, ranges.start(0));
    if (trim !== null && !buffer.updating) buffer.remove(0, trim);
  }
}
