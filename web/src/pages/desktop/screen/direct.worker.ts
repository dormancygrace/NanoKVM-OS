import Queue from 'yocto-queue';

import { ConnectRecovery, RECOVERY_RECONNECT_DELAY } from '@/lib/connect-recovery.ts';
import { DIRECT_H264_CODEC, DIRECT_H265_CODEC } from '@/lib/encoder.ts';

import { DelayMeter } from './delay-meter.ts';
import { DirectMetrics } from './direct-metrics.ts';
import { DirectOutput } from './direct-output';
import { DirectPlayout } from './direct-playout.ts';
import type { TargetSize } from './display-size';
import { H265Muxer } from './h265-mp4.ts';
import type { Settings, Status } from './render-policy';
import { probeTimeout } from './stall-check.ts';
import { fullVisibleRect, h265PictureSize } from './visible-rect.ts';

let rendererStatus: Status = { backend: 'canvas' };

let output: DirectOutput | undefined;
let rendering: boolean = false;
let flushScheduled: boolean = false;
let decoder: VideoDecoder | null = null;
// Set when the page plays the stream itself (h265-mse.tsx): the pictures go to
// it as MP4 fragments, and no decoder and no canvas are used here.
let mse: {
  sampleEntry: 'hvc1' | 'hev1';
  muxer: H265Muxer | null;
  pending: { timestamp: number; key: boolean }[];
} | null = null;
let streamUrl: string | null = null;
let socket: WebSocket | null = null;
let reconnectTimer: ReturnType<typeof setTimeout> | null = null;
const initialReconnectDelayMs = 250;
let reconnectDelayMs = initialReconnectDelayMs;
// After a lost connection, attempts time out and retry soon (see ConnectRecovery).
const recovery = new ConnectRecovery();
let connectTimer: ReturnType<typeof setTimeout> | null = null;
let stopped = false;
// The page is hidden and nothing records it (use-hidden-stop.ts): no connection
// until it is shown. The canvas or the video keeps its last picture.
let paused = false;
let openMs = 0;
// The server's instanceMessage on the open socket; null until it arrives.
let serverInstance: number | null = null;
let probe: WebSocket | null = null;
let resyncRequested = false;
let pendingAckTimestamp: number | null = null;
// A keyframe (a stream start or resync) is acknowledged without batching.
let pendingAckKeyFrame = false;
let decodeBackpressured = false;
let reportedFrameWidth = 0;
let reportedFrameHeight = 0;
// The picture size in the key frames of the current decoder's H.265 stream;
// null until one is read.
let pictureSize: { width: number; height: number } | null = null;
let renderMode: 'immediate' | 'vsync' | 'paced' = 'paced';
let playout = new DirectPlayout<VideoFrame>();
let metrics: DirectMetrics | null = null;
// Measures while the page shows the delay (delay-meter.ts).
let delay: DelayMeter | null = null;
let delayTimer: ReturnType<typeof setInterval> | null = null;
let animationRequest: number | null = null;
let reportTimer: ReturnType<typeof setInterval> | null = null;
let paintSerial = 0;
let observedPaintSerial = 0;
let lastDisplayedTimestamp: number | null = null;
let paintedTimestamp: number | null = null;
let playoutDelayMs: number | 'adaptive' = 'adaptive';
let flowControl = true;
let decoderPreference: 'prefer-hardware' | 'prefer-software' | 'no-preference' = 'prefer-hardware';

let allowHardwareFallback = false;

const maxQueuedFrames = 1;
const maxReconnectDelayMs = 5_000;
const frameAckMessage = 2;
const streamResyncMessage = 3;
// Asks for a keyframe without a resync; older servers ignore it.
const keyframeRequestMessage = 4;
// The server's first message on a socket: [5][instance ID, uint32 LE].
const instanceMessage = 5;
// Page to server: [6][number, uint64 LE]; back: the same nine bytes and the
// clock of the frames' timestamps, uint64 LE. Older servers ignore it.
const clockMessage = 6;
// The most frames the page takes ahead of its ACKs; most_flow_window in
// server-cpp/src/video/flow_window.hpp is the same number. The server chooses
// how many it sends from the round trip: 8 on a near connection, more on a
// distant one.
const flowControlWindow = 48;
// ACKs go out as soon as a frame is handed to the decoder, so the window only
// has to cover the round trip. They are withheld from decoderHighWatermark
// queued chunks until the queue falls to decoderLowWatermark; the frames on
// their way still arrive then, and maxPendingDecodes leaves room for them.
const decoderHighWatermark = 6;
const decoderLowWatermark = 3;
// Without flow control nothing else holds the server back.
const maxPendingDecodes = () => (flowControl ? decoderHighWatermark + flowControlWindow + 2 : 16);
const frameQueue = new Queue<VideoFrame>();
const frameChannel = new MessageChannel();

type WorkerMessage = {
  settings?: Settings;
  display?: TargetSize;
  type:
    | 'resize'
    | 'renderer'
    | 'video'
    | 'stop'
    | 'screenshot'
    | 'record'
    | 'keyframe'
    | 'check'
    | 'pause'
    | 'delay'
    | 'mse'
    | 'mse-buffered'
    | 'mse-restart'
    | 'mse-keyframe';
  record?: boolean;
  shown?: boolean;
  paused?: boolean;
  sampleEntry?: 'hvc1' | 'hev1';
  timestamp?: number;
  requestId?: number;
  codec?: 'h264' | 'h265';
  canvas?: OffscreenCanvas;
  url?: string;
  renderMode?: 'immediate' | 'vsync' | 'paced';
  diagnostics?: boolean;
  decoderPreference?: 'prefer-hardware' | 'prefer-software' | 'no-preference';
  playoutDelayMs?: number;
  flowControl?: boolean;
};

let codec: 'h264' | 'h265' = 'h264';
// While recording, every frame given to the decoder is also posted to the
// page: the recording has the same decodable sequence the picture has.
let recording = false;

frameChannel.port1.onmessage = () => {
  flushScheduled = false;
  processFrameQueue();
};

self.onmessage = (event: MessageEvent<WorkerMessage>) => {
  const { type, codec: requestedCodec, canvas: offscreenCanvas, url } = event.data;

  switch (type) {
    case 'video': {
      if (!offscreenCanvas || !url || !requestedCodec) {
        return;
      }

      codec = requestedCodec;

      reportedFrameWidth = 0;
      reportedFrameHeight = 0;
      renderMode = event.data.renderMode ?? 'paced';
      playoutDelayMs = [20, 35, 50].includes(event.data.playoutDelayMs ?? -1)
        ? event.data.playoutDelayMs!
        : 'adaptive';
      playout = new DirectPlayout<VideoFrame>(renderMode === 'paced' ? playoutDelayMs : 0);
      metrics = event.data.diagnostics ? new DirectMetrics() : null;
      const override = event.data.diagnostics ? event.data.decoderPreference : undefined;
      const explicitPreference =
        override === 'prefer-software' ||
        override === 'prefer-hardware' ||
        override === 'no-preference';
      // H.264 software preference avoids substantial decoder output buffering
      // observed in Chrome on Windows. Preferences remain browser hints.
      decoderPreference = explicitPreference
        ? override
        : codec === 'h264'
          ? 'prefer-software'
          : 'prefer-hardware';
      allowHardwareFallback = !explicitPreference && codec === 'h264';
      flowControl = event.data.flowControl !== false;
      output = new DirectOutput(
        offscreenCanvas,
        event.data.settings ?? { backend: 'auto', high: false },
        event.data.display ?? { width: 0, height: 0 },
        (status) => {
          rendererStatus = status;
          self.postMessage({ type: 'renderer', status });
        },
        requestKeyframe
      );
      streamUrl = url;
      stopped = false;
      if (renderMode !== 'immediate' || metrics) startAnimation();
      if (metrics)
        reportTimer = setInterval(() => {
          self.postMessage({
            type: 'direct-stats',
            stats: metrics!.snapshot({
              renderer: rendererStatus.backend,
              rendererFallback: rendererStatus.reason ?? '',
              renderMode,
              decoderPreference,
              playoutDelayMs: playout.delayMs,
              adaptivePlayout: Number(playout.adaptive),
              flowControl: Number(flowControl),
              decodeQueue: decoder?.decodeQueueSize ?? 0,
              renderQueue: playout.size,
              playoutDrops: playout.dropped
            })
          });
        }, 1000);
      connect();
      break;
    }
    case 'mse':
      if (!url || !event.data.sampleEntry) return;
      codec = 'h265';
      mse = { sampleEntry: event.data.sampleEntry, muxer: null, pending: [] };
      streamUrl = url;
      stopped = false;
      connect();
      break;
    case 'mse-buffered':
      pictureBuffered(event.data.timestamp ?? 0);
      break;
    case 'mse-restart':
      // The page plays from a new buffer: from the next key frame on.
      resetDecoder();
      requestStreamResync();
      break;
    case 'mse-keyframe':
      requestKeyframe();
      break;
    case 'renderer':
      if (event.data.settings) output?.configure(event.data.settings);
      break;
    case 'resize':
      if (event.data.display) output?.resize(event.data.display);
      break;
    case 'stop':
      output?.dispose();
      output = undefined;
      stopped = true;
      clearReconnectTimer();
      disconnect();
      probe?.close();
      resetDecoder();
      if (animationRequest !== null) cancelAnimationFrame(animationRequest);
      animationRequest = null;
      if (reportTimer !== null) clearInterval(reportTimer);
      reportTimer = null;
      measureDelay(false);
      break;
    case 'screenshot':
      void captureScreenshot(event.data.requestId);
      break;
    case 'record':
      recording = event.data.record === true;
      if (recording) requestKeyframe();
      break;
    case 'keyframe':
      if (recording) requestKeyframe();
      break;
    case 'check':
      checkSocket();
      break;
    case 'pause':
      setPaused(event.data.paused === true);
      break;
    case 'delay':
      measureDelay(event.data.shown === true);
      break;
  }
};

function setPaused(value: boolean) {
  if (paused === value) return;
  paused = value;
  clearReconnectTimer();
  if (paused) {
    probe?.close();
    disconnect();
    resetStream();
    return;
  }
  reconnectDelayMs = initialReconnectDelayMs;
  connect();
}

function measureDelay(shown: boolean) {
  if (delayTimer !== null) clearInterval(delayTimer);
  delayTimer = null;
  delay = null;
  if (!shown || stopped) return;
  delay = new DelayMeter(performance.now());
  requestClock();
  delayTimer = setInterval(() => {
    if (!delay) return;
    self.postMessage({ type: 'delay', delay: delay.take(performance.now()) });
    requestClock();
  }, 1000);
}

function requestClock() {
  const currentSocket = socket;
  if (!currentSocket || currentSocket.readyState !== WebSocket.OPEN) return;
  const message = new ArrayBuffer(9);
  const view = new DataView(message);
  view.setUint8(0, clockMessage);
  view.setBigUint64(1, BigInt(Math.round(performance.now() * 1000)), true);
  try {
    currentSocket.send(message);
  } catch {
    currentSocket.close();
  }
}

function readClock(message: ArrayBuffer): boolean {
  if (message.byteLength !== 17) return false;
  const view = new DataView(message);
  if (view.getUint8(0) !== clockMessage) return false;
  delay?.answer(
    Number(view.getBigUint64(1, true)) / 1000,
    Number(view.getBigUint64(9, true)),
    performance.now()
  );
  return true;
}

async function captureScreenshot(requestId?: number) {
  if (!requestId) return;
  if (!output || paintSerial === 0) {
    self.postMessage({ type: 'screenshot-result', requestId, code: 'no-frame' });
    return;
  }
  try {
    const blob = await output.capture();
    self.postMessage({ type: 'screenshot-result', requestId, blob });
  } catch {
    self.postMessage({ type: 'screenshot-result', requestId, code: 'encode-failed' });
  }
}

function connect() {
  if (stopped || paused || !streamUrl || socket) {
    return;
  }

  try {
    const url = new URL(streamUrl);
    if (flowControl) url.searchParams.set('flow', String(flowControlWindow));
    const createdAt = performance.now();
    const nextSocket = new WebSocket(url);
    nextSocket.binaryType = 'arraybuffer';
    socket = nextSocket;
    let opened = false;
    const timeout = recovery.connectTimeout(createdAt);
    if (timeout !== null) {
      connectTimer = setTimeout(() => {
        connectTimer = null;
        if (nextSocket.readyState === WebSocket.CONNECTING) nextSocket.close();
      }, timeout);
    }

    nextSocket.onopen = () => {
      if (socket !== nextSocket || stopped) {
        return;
      }

      clearConnectTimer();
      opened = true;
      openMs = performance.now() - createdAt;
      serverInstance = null;
      recovery.opened(openMs);
      reconnectDelayMs = initialReconnectDelayMs;
      resyncRequested = false;
      pendingAckTimestamp = null;
      clearAcks();
      decodeBackpressured = false;
      if (delay) {
        delay.reset();
        requestClock();
      }
    };

    nextSocket.onmessage = (event) => {
      if (socket !== nextSocket || stopped || !(event.data instanceof ArrayBuffer)) {
        return;
      }

      const instance = readInstance(event.data);
      if (instance !== null) serverInstance = instance;
      else if (!readClock(event.data)) handleWsMessage(event.data);
    };

    nextSocket.onerror = () => {
      if (socket === nextSocket) {
        nextSocket.close();
      }
    };

    nextSocket.onclose = (event) => {
      if (socket !== nextSocket) {
        return;
      }

      socket = null;
      clearConnectTimer();
      if (opened) recovery.lost(performance.now());
      resetStream();

      if (event.code === 1008) {
        stopped = true;
        reportFatalError('encoder-conflict', event.reason);
        return;
      }
      scheduleReconnect();
    };
  } catch (error) {
    console.error('Failed to create Direct %s WebSocket:', codec.toUpperCase(), error);
    scheduleReconnect();
  }
}

function resetStream() {
  resyncRequested = false;
  pendingAckTimestamp = null;
  clearAcks();
  decodeBackpressured = false;
  resetDecoder();
}

// The page's /api/ws came back after a loss. A power cut sends no close, so the
// old socket can look alive for about 28 s, and a socket waiting out a network
// blip looks the same from here. A probe socket asks the server for its
// instance: a different one means the server restarted and the old socket is
// dead. A probe that fails or times out leaves the socket alone.
function checkSocket() {
  if (stopped || !streamUrl || probe || serverInstance === null) return;
  if (socket?.readyState !== WebSocket.OPEN) return;
  const checked = socket;
  const checkedInstance = serverInstance;
  const url = new URL(streamUrl);
  url.searchParams.set('probe', '1');
  const current = new WebSocket(url);
  current.binaryType = 'arraybuffer';
  probe = current;
  const timeout = setTimeout(() => current.close(), probeTimeout(openMs));
  current.onmessage = (event) => {
    current.close();
    const instance = readInstance(event.data);
    if (instance === null || instance === checkedInstance) return;
    if (socket !== checked || stopped) return;
    recovery.lost(performance.now());
    disconnect();
    resetStream();
    clearReconnectTimer();
    reconnectDelayMs = initialReconnectDelayMs;
    connect();
  };
  current.onclose = () => {
    clearTimeout(timeout);
    if (probe === current) probe = null;
  };
}

function readInstance(message: unknown): number | null {
  if (!(message instanceof ArrayBuffer) || message.byteLength !== 5) return null;
  const view = new DataView(message);
  return view.getUint8(0) === instanceMessage ? view.getUint32(1, true) : null;
}

function disconnect() {
  const currentSocket = socket;
  socket = null;
  clearConnectTimer();

  if (currentSocket && currentSocket.readyState !== WebSocket.CLOSED) {
    currentSocket.close();
  }
}

function scheduleReconnect() {
  if (stopped || paused || reconnectTimer !== null || !streamUrl) {
    return;
  }

  // Soon after a lost connection each attempt already takes up to the connect timeout,
  // so the delay is capped there instead of growing.
  const recovering = recovery.recovering(performance.now());
  const delay = recovering
    ? Math.min(reconnectDelayMs, RECOVERY_RECONNECT_DELAY)
    : reconnectDelayMs;
  reconnectDelayMs = Math.min(reconnectDelayMs * 2, maxReconnectDelayMs);
  reconnectTimer = setTimeout(() => {
    reconnectTimer = null;
    connect();
  }, delay);
}

function clearConnectTimer() {
  if (connectTimer !== null) {
    clearTimeout(connectTimer);
    connectTimer = null;
  }
}

function clearReconnectTimer() {
  if (reconnectTimer !== null) {
    clearTimeout(reconnectTimer);
    reconnectTimer = null;
  }
}

function handleWsMessage(message: ArrayBuffer) {
  try {
    if (message.byteLength < 9) {
      return;
    }

    const view = new DataView(message);
    const isKeyFrame = view.getUint8(0) === 1;
    const timestamp = Number(view.getBigUint64(1, true));
    metrics?.receive(timestamp);
    delay?.received(timestamp, performance.now());
    metrics?.event('source', timestamp / 1000);
    metrics?.count('receivedBytes', message.byteLength);
    if (isKeyFrame) metrics?.event('keyframes');
    const data = new Uint8Array(message, 9);

    if (mse) {
      muxPicture(mse, isKeyFrame, timestamp, data);
      return;
    }

    // TCP already applies transport backpressure. Bound local decode work too:
    // a slow decoder must rejoin at an IDR, never accumulate a stale movie.
    if (decoder && decoder.decodeQueueSize >= maxPendingDecodes()) {
      metrics?.count('decodeOverloads');
      requestStreamResync();
      resetDecoder();
      return;
    }

    // The frames of a decoder are drawn with the picture size of its stream
    // (withFullVisibleRect), so a stream of another size gets a new decoder.
    const keyFrameSize = isKeyFrame && codec === 'h265' ? h265PictureSize(data) : null;
    if (
      decoder &&
      keyFrameSize &&
      (keyFrameSize.width !== pictureSize?.width || keyFrameSize.height !== pictureSize?.height)
    ) {
      resetDecoder();
    }

    if (!decoder) {
      if (!isKeyFrame) {
        requestStreamResync();
        return;
      }

      resyncRequested = false;
      const initial = createDecoder();
      if (!initial) {
        requestStreamResync();
        return;
      }

      decoder = initial;
      resyncRequested = false;
    }
    if (keyFrameSize) pictureSize = keyFrameSize;

    if (decoder?.state === 'configured') {
      if (recording) postRecordedFrame(isKeyFrame, timestamp, data);
      decode(decoder, isKeyFrame, timestamp, data);
    }
  } catch (error) {
    console.error('Error processing WebSocket message in worker:', error);
  }
}

// As with a decoder: the page answers for every picture that its buffer took,
// and a page that does not keep up starts again at a key frame.
function muxPicture(
  target: NonNullable<typeof mse>,
  isKeyFrame: boolean,
  timestamp: number,
  data: Uint8Array
) {
  if (target.pending.length >= maxPendingDecodes()) {
    resetDecoder();
    requestStreamResync();
    return;
  }
  if (!target.muxer) {
    if (!isKeyFrame) {
      requestStreamResync();
      return;
    }
    target.muxer = new H265Muxer(target.sampleEntry);
    self.postMessage({ type: 'mse-start' });
  }
  const picture = target.muxer.push(isKeyFrame, timestamp, data);
  if (!picture) {
    requestStreamResync();
    return;
  }
  resyncRequested = false;
  if (picture.init) {
    reportedFrameWidth = picture.init.width;
    reportedFrameHeight = picture.init.height;
  }
  if (recording) postRecordedFrame(isKeyFrame, timestamp, data);
  target.pending.push({ timestamp, key: isKeyFrame });
  const transfer = [picture.data.buffer as ArrayBuffer];
  if (picture.init) transfer.push(picture.init.data.buffer as ArrayBuffer);
  self.postMessage({ type: 'mse-picture', timestamp, picture }, { transfer });
}

function pictureBuffered(timestamp: number) {
  while (mse?.pending.length && mse.pending[0].timestamp <= timestamp) {
    const picture = mse.pending.shift()!;
    acknowledgeFrame(picture.timestamp, picture.key);
  }
}

function createDecoder(): VideoDecoder | null {
  if (!self.VideoDecoder) {
    reportFatalError('unsupported-codec');
    stopped = true;
    disconnect();
    return null;
  }

  let instance: VideoDecoder | null = null;
  const init = {
    output: (frame: VideoFrame) => {
      handleDecodedFrame(instance, frame);
    },
    error: () => {
      if (decoder === instance) {
        fallbackToHardware();
        requestStreamResync();
        resetDecoder();
      }
    }
  };

  try {
    instance = new VideoDecoder(init);
    const configuredDecoder = instance;
    instance.ondequeue = () => {
      releaseDecodeBackpressure(configuredDecoder);
    };
    instance.configure({
      codec: codec === 'h265' ? DIRECT_H265_CODEC : DIRECT_H264_CODEC,
      hardwareAcceleration: decoderPreference,
      optimizeForLatency: true
    });
    return instance;
  } catch (err) {
    if (instance && instance.state !== 'closed') {
      instance.close();
    }
    if (fallbackToHardware()) return createDecoder();
    console.error('Failed to configure the Direct %s decoder:', codec.toUpperCase(), err);
    reportFatalError('unsupported-codec');
    stopped = true;
    disconnect();
    return null;
  }
}

// One-way for this stream, including reconnects: never oscillate after an error.
// Explicit diagnostic preferences must remain fixed for comparable measurements.
function fallbackToHardware(): boolean {
  if (!allowHardwareFallback || decoderPreference !== 'prefer-software') return false;
  allowHardwareFallback = false;
  decoderPreference = 'prefer-hardware';
  metrics?.count('decoderFallbacks');
  return true;
}

function reportFatalError(code: 'encoder-conflict' | 'unsupported-codec', detail?: string) {
  self.postMessage({ type: 'stream-error', code, detail });
}

function handleDecodedFrame(source: VideoDecoder | null, frame: VideoFrame) {
  if (!source) {
    frame.close();
    return;
  }

  if (source !== decoder) {
    frame.close();
    return;
  }

  metrics?.decode(frame.timestamp);
  delay?.decoded(frame.timestamp, performance.now());
  if (renderMode !== 'immediate') {
    playout.push(frame, performance.now());
    return;
  }

  frameQueue.enqueue(frame);
  while (frameQueue.size > maxQueuedFrames) {
    const droppedFrame = frameQueue.dequeue();
    if (droppedFrame) {
      droppedFrame.close();
      metrics?.count('renderDropped');
    }
  }

  if (!rendering) {
    rendering = true;
    scheduleFrameQueue();
  }
}

function decode(target: VideoDecoder, isKeyFrame: boolean, timestamp: number, data: Uint8Array) {
  const chunk = new EncodedVideoChunk({
    type: isKeyFrame ? 'key' : 'delta',
    timestamp: timestamp,
    data: data
  });

  try {
    target.decode(chunk);
    pendingAckTimestamp = timestamp;
    pendingAckKeyFrame ||= isKeyFrame;
    if (target.decodeQueueSize >= decoderHighWatermark) {
      decodeBackpressured = true;
    }
    releaseDecodeBackpressure(target);
  } catch (err: any) {
    if (fallbackToHardware() || err.name === 'TypeError' || err.message?.includes('configured')) {
      requestStreamResync();
      resetDecoder();
    }
  }
}

function processFrameQueue() {
  const frame = frameQueue.dequeue();
  if (frame) {
    try {
      renderFrame(frame);
    } catch (error) {
      console.error('Failed to render Direct %s frame:', codec.toUpperCase(), error);
      requestStreamResync();
      resetDecoder();
      return;
    }
  }

  if (frameQueue.size > 0) {
    scheduleFrameQueue();
  } else {
    rendering = false;
  }
}

function scheduleFrameQueue() {
  if (flushScheduled) {
    return;
  }

  flushScheduled = true;
  frameChannel.port2.postMessage(null);
}

function startAnimation() {
  try {
    animationRequest = requestAnimationFrame(onAnimation);
  } catch {
    // Some worker owners cannot provide animation frames. Preserve playback.
    renderMode = 'immediate';
    playout.reset();
    metrics?.count('animationUnavailable');
  }
}

function onAnimation() {
  if (stopped) return;
  metrics?.event('refresh');
  if (paintSerial !== observedPaintSerial) {
    metrics?.event('displayUpdate');
    metrics?.count('overwrittenBeforeRefresh', Math.max(0, paintSerial - observedPaintSerial - 1));
    if (paintedTimestamp !== null && lastDisplayedTimestamp !== null) {
      metrics?.event('mediaAdvance', paintedTimestamp / 1000);
    }
    lastDisplayedTimestamp = paintedTimestamp;
    observedPaintSerial = paintSerial;
  }
  if (renderMode !== 'immediate') {
    const frame = playout.take(performance.now());
    if (frame) {
      try {
        renderFrame(frame);
      } catch {
        metrics?.count('renderErrors');
        requestStreamResync();
        resetDecoder();
      }
    }
  }
  startAnimation();
}

// Edge reports a 1280x720 visible rectangle for its hardware HEVC frames
// whatever the picture size (visible-rect.ts). The corrected frame shares the
// decoded pixels.
function withFullVisibleRect(frame: VideoFrame): VideoFrame {
  const rect = fullVisibleRect(frame, pictureSize);
  if (!rect) return frame;
  try {
    return new VideoFrame(frame, {
      visibleRect: rect,
      displayWidth: rect.width,
      displayHeight: rect.height
    });
  } catch {
    return frame;
  }
}

function renderFrame(decoded: VideoFrame) {
  if (!output) {
    decoded.close();
    return;
  }

  const frame = withFullVisibleRect(decoded);
  try {
    if (!output.paint(frame)) {
      metrics?.count('renderDropped');
      return;
    }
    paintSerial++;
    paintedTimestamp = frame.timestamp;
    metrics?.paint(frame.timestamp);
    delay?.shown(frame.timestamp, performance.now());

    if (reportedFrameWidth !== frame.displayWidth || reportedFrameHeight !== frame.displayHeight) {
      reportedFrameWidth = frame.displayWidth;
      reportedFrameHeight = frame.displayHeight;
      self.postMessage({
        type: 'frame-size',
        width: reportedFrameWidth,
        height: reportedFrameHeight
      });
    }
  } finally {
    if (frame !== decoded) frame.close();
    decoded.close();
  }
}

function resetDecoder() {
  metrics?.count('decoderResets');
  playout.reset();
  if (decoder && decoder.state !== 'closed') {
    try {
      decoder.close();
    } catch (err) {
      console.log(err);
    }
  }

  decoder = null;
  if (mse) {
    mse.muxer = null;
    mse.pending = [];
  }
  pictureSize = null;
  pendingAckTimestamp = null;
  clearAcks();
  decodeBackpressured = false;
  rendering = false;
  flushScheduled = false;

  Array.from(frameQueue.drain()).forEach((frame) => frame.close());
}

function releaseDecodeBackpressure(source: VideoDecoder) {
  if (source !== decoder || pendingAckTimestamp === null) {
    return;
  }

  if (decodeBackpressured && source.decodeQueueSize > decoderLowWatermark) {
    return;
  }

  const released = decodeBackpressured;
  decodeBackpressured = false;
  acknowledgeFrame(pendingAckTimestamp, released || pendingAckKeyFrame);
  pendingAckTimestamp = null;
  pendingAckKeyFrame = false;
}

// ACKs are cumulative and the server sends at least 8 frames ahead of them.
// Sending one per frame costs the single-core device a TLS read and a writer
// wakeup per frame, so acknowledge every ackBatch frames and at most ackDelayMs
// after the first unacknowledged one; the device never runs out of credits on
// the way. Releasing decoder backpressure acknowledges at once: the window may
// be full.
const ackBatch = 4;
const ackDelayMs = 40;
let unackedFrames = 0;
let unackedTimestamp = 0;
let ackTimer: ReturnType<typeof setTimeout> | null = null;

function acknowledgeFrame(timestamp: number, now = false) {
  if (!flowControl) return;
  unackedTimestamp = timestamp;
  unackedFrames++;
  if (now || unackedFrames >= ackBatch) {
    flushAck();
  } else {
    ackTimer ??= setTimeout(flushAck, ackDelayMs);
  }
}

function clearAcks() {
  if (ackTimer !== null) clearTimeout(ackTimer);
  ackTimer = null;
  unackedFrames = 0;
}

function flushAck() {
  const pending = unackedFrames > 0;
  clearAcks();
  if (pending) sendAck(unackedTimestamp);
}

function sendAck(timestamp: number) {
  const currentSocket = socket;
  if (!currentSocket || currentSocket.readyState !== WebSocket.OPEN) {
    return;
  }

  const message = new ArrayBuffer(9);
  const view = new DataView(message);
  view.setUint8(0, frameAckMessage);
  view.setBigUint64(1, BigInt(timestamp), true);
  try {
    currentSocket.send(message);
  } catch {
    currentSocket.close();
  }
}

function postRecordedFrame(isKeyFrame: boolean, timestamp: number, data: Uint8Array) {
  const copy = data.slice();
  self.postMessage(
    {
      type: 'record-packet',
      packet: {
        key: isKeyFrame,
        timestamp,
        receivedAt: performance.timeOrigin + performance.now(),
        width: reportedFrameWidth,
        height: reportedFrameHeight,
        data: copy
      }
    },
    { transfer: [copy.buffer] }
  );
}

function requestKeyframe() {
  const currentSocket = socket;
  if (!currentSocket || currentSocket.readyState !== WebSocket.OPEN) return;
  try {
    currentSocket.send(new Uint8Array([keyframeRequestMessage]));
  } catch {
    currentSocket.close();
  }
}

function requestStreamResync() {
  if (resyncRequested) {
    return;
  }

  const currentSocket = socket;
  if (!currentSocket || currentSocket.readyState !== WebSocket.OPEN) {
    return;
  }

  try {
    currentSocket.send(new Uint8Array([streamResyncMessage]));
    metrics?.count('resyncRequests');
    resyncRequested = true;
  } catch {
    currentSocket.close();
  }
}
