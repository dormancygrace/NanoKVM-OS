// The encoder of the webcam for the computer (useUsbWebcam). It keeps the
// newest camera picture the page hands over and encodes one at the rate the
// computer chose, as soon as the previous frame is through, in the format the
// computer chose: MJPEG, H.264 or YUYV. A worker, because a page encodes
// canvases only when it gets to render, about once a second while its window
// is covered or another tab is in front.

export type WebcamFormat = 'mjpeg' | 'h264' | 'yuyv';

export type EncoderIn =
  | {
      type: 'start';
      generation: number;
      format: WebcamFormat;
      width: number;
      height: number;
      intervalMs: number;
      quality: number;
    }
  | { type: 'stop' }
  | { type: 'picture'; picture: VideoFrame | ImageBitmap }
  | { type: 'ack' }
  | { type: 'window'; frames: number }
  | { type: 'key' };

export type EncoderOut =
  | { type: 'frame'; generation: number; data: ArrayBuffer | Blob }
  | { type: 'unsupported'; generation: number };

let generation = 0;
let format: WebcamFormat = 'mjpeg';
let canvas: OffscreenCanvas | null = null;
let context: OffscreenCanvasRenderingContext2D | null = null;
let quality = 0.8;
let timer: ReturnType<typeof setInterval> | undefined;
let jpegTimer: ReturnType<typeof setTimeout> | undefined;
let busy = false;
let blockedSince = 0;
let networkShare = 1;
let jpegQuality = quality;
let nextJpeg = 0;
let latest: VideoFrame | ImageBitmap | null = null;
let inFlight = 0;
let windowFrames = 1;
let encoder: VideoEncoder | null = null;
let timestamp = 0;
let intervalUs = 33333;
// SPS and PPS of the last key frame that had them, for one that has not.
let parameterSets: Uint8Array | null = null;
// H.264 frames between key frames depend on the frames before them. The USB
// service takes them once it has asked for a key frame ("key"); an older one
// never asks and gets key frames only. It asks again when a frame was lost,
// and a key frame goes out every two seconds anyway: a frame the computer
// lost on its side is not reported.
const keyEveryMs = 2000;
let dependentFrames = false;
let wantKey = true;
let lastKey = 0;
// When the next H.264 frame is due. A camera picture is encoded as it comes
// rather than at the next tick of a timer that drifts against the camera.
let nextH264 = 0;

function release(picture: VideoFrame | ImageBitmap | null) {
  picture?.close();
}

function send(data: ArrayBuffer) {
  busy = false;
  inFlight++;
  const out: EncoderOut = { type: 'frame', generation, data };
  self.postMessage(out, { transfer: [data] });
  if (format === 'h264') encodeOtherFormat();
}

// The part of the picture with the frame's aspect ratio, centred.
function cover(sw: number, sh: number, w: number, h: number): [number, number, number, number] {
  if (sw * h > sh * w) {
    const cw = (sh * w) / h;
    return [(sw - cw) / 2, 0, cw, sh];
  }
  const ch = (sw * h) / w;
  return [0, (sh - ch) / 2, sw, ch];
}

function drawPicture(ctx: OffscreenCanvasRenderingContext2D, picture: VideoFrame | ImageBitmap) {
  const w = 'displayWidth' in picture ? picture.displayWidth : picture.width;
  const h = 'displayHeight' in picture ? picture.displayHeight : picture.height;
  const { width, height } = ctx.canvas;
  try {
    ctx.drawImage(picture, ...cover(w, h, width, height), 0, 0, width, height);
  } finally {
    picture.close();
  }
}

// The NAL units of an Annex B access unit, as [type, start, end] with the start code.
function nalUnits(b: Uint8Array): [number, number, number][] {
  const starts: number[] = [];
  for (let i = 0; i + 3 <= b.length; i++) {
    if (b[i] === 0 && b[i + 1] === 0 && b[i + 2] === 1) {
      starts.push(i > 0 && b[i - 1] === 0 ? i - 1 : i);
      i += 2;
    }
  }
  return starts.map((s, k) => {
    const header = b[s + 2] === 1 ? s + 3 : s + 4;
    return [b[header] & 0x1f, s, k + 1 < starts.length ? starts[k + 1] : b.length];
  });
}

// A key frame stands alone for the computer: an IDR picture with its SPS and PPS.
function withParameterSets(unit: Uint8Array): Uint8Array {
  const nals = nalUnits(unit);
  const sets = nals.filter(([type]) => type === 7 || type === 8);
  if (sets.length) {
    parameterSets = unit.slice(sets[0][1], sets[sets.length - 1][2]);
    return unit;
  }
  if (!parameterSets) return unit;
  const out = new Uint8Array(parameterSets.length + unit.length);
  out.set(parameterSets);
  out.set(unit, parameterSets.length);
  return out;
}

// BT.601 limited range, the colours of a USB camera; one U and V per pixel pair.
function toYuyv(rgba: Uint8ClampedArray, w: number, h: number): ArrayBuffer {
  const out = new Uint8Array(w * h * 2);
  for (let i = 0, o = 0; i < w * h * 4; i += 8, o += 4) {
    const r0 = rgba[i],
      g0 = rgba[i + 1],
      b0 = rgba[i + 2];
    const r1 = rgba[i + 4],
      g1 = rgba[i + 5],
      b1 = rgba[i + 6];
    const r = r0 + r1,
      g = g0 + g1,
      b = b0 + b1;
    out[o] = ((66 * r0 + 129 * g0 + 25 * b0 + 128) >> 8) + 16;
    out[o + 1] = ((-38 * r - 74 * g + 112 * b + 256) >> 9) + 128;
    out[o + 2] = ((66 * r1 + 129 * g1 + 25 * b1 + 128) >> 8) + 16;
    out[o + 3] = ((112 * r - 94 * g - 18 * b + 256) >> 9) + 128;
  }
  return out.buffer;
}

function failH264() {
  stop();
  self.postMessage({ type: 'unsupported', generation } satisfies EncoderOut);
}

async function startH264(surface: OffscreenCanvas, fps: number) {
  if (typeof VideoEncoder === 'undefined') {
    failH264();
    return;
  }
  const { width, height } = surface;
  // Key frames only: half a bit per pixel, within the 4 MB/s of the link at
  // most 24 Mbit/s. With dependent frames a quarter of that is as good, and a
  // key frame stays well under the 460800 bytes the USB function takes.
  const bitrate = dependentFrames
    ? Math.min(8_000_000, Math.max(200_000, Math.round(width * height * fps * 0.125)))
    : Math.min(24_000_000, Math.round(width * height * fps * 0.5));
  const base = {
    width,
    height,
    bitrate,
    framerate: fps,
    latencyMode: 'realtime' as const,
    avc: { format: 'annexb' as const }
  };
  // Constrained Baseline, Main, High; level 4.0 covers 1920x1080 at 30.
  for (const codec of ['avc1.42E028', 'avc1.4D0028', 'avc1.640028']) {
    const config: VideoEncoderConfig = { ...base, codec };
    try {
      const { supported } = await VideoEncoder.isConfigSupported(config);
      if (surface !== canvas) return;
      if (!supported) continue;
      const created = new VideoEncoder({
        output: (chunk) => {
          if (encoder !== created) return;
          const data = new Uint8Array(chunk.byteLength);
          chunk.copyTo(data);
          const unit = chunk.type === 'key' ? withParameterSets(data) : data;
          send(unit.buffer as ArrayBuffer);
        },
        error: () => {
          if (encoder === created) failH264();
        }
      });
      encoder = created;
      created.configure(config);
      return;
    } catch {
      if (surface !== canvas) return;
      if (encoder && encoder.state !== 'closed') encoder.close();
      encoder = null;
    }
  }
  failH264();
}

// Overlap encoding with frames already on the wire. With no credit, retain
// only the newest camera picture. A slow link never accumulates encoded JPEGs.
async function pumpJpeg() {
  if (format !== 'mjpeg' || !canvas || !context || busy || !latest) return;
  const now = performance.now();
  const interval = intervalUs / 1000;
  if (inFlight >= windowFrames) {
    if (!blockedSince) blockedSince = now;
    return;
  }
  if (jpegTimer !== undefined) return;
  if (blockedSince && now - blockedSince > interval / 2) {
    networkShare = Math.max(0.25, networkShare * 0.85);
  }
  blockedSince = 0;
  const wait = nextJpeg - now;
  if (wait > 1) {
    jpegTimer = setTimeout(() => {
      jpegTimer = undefined;
      void pumpJpeg();
    }, wait);
    return;
  }
  nextJpeg = Math.max(nextJpeg + interval, now + interval / 2);
  const encoding = canvas;
  const ctx = context;
  const picture = latest;
  latest = null;
  busy = true;
  try {
    drawPicture(ctx, picture);
    const blob = await encoding.convertToBlob({ type: 'image/jpeg', quality: jpegQuality });
    if (encoding !== canvas) return;
    // 1024 bytes per 250 us. Leave room for payload headers and jitter.
    const budget = 3200 * interval * networkShare;
    const ratio = budget / blob.size;
    if (ratio < 1) {
      const previous = jpegQuality;
      jpegQuality = Math.max(0.02, jpegQuality * Math.max(0.2, ratio));
      if (blob.size > budget * 1.2 && jpegQuality < previous) return;
    } else if (ratio > 1.2) {
      jpegQuality = Math.min(quality, jpegQuality + 0.01);
    }
    inFlight++;
    self.postMessage({ type: 'frame', generation, data: blob } satisfies EncoderOut);
    networkShare = Math.min(1, networkShare + 0.002);
  } catch {
    // A camera may stop or release its backing surface during a mode change.
  } finally {
    if (encoding === canvas) {
      busy = false;
      void pumpJpeg();
    }
  }
}

function encodeOtherFormat() {
  // Dependent frames arrive in order and none is replaced on the way, so
  // several may be on the wire, as with MJPEG: waiting for each one's
  // acknowledgement costs frames when the network takes longer than a frame.
  const limit = format === 'h264' && dependentFrames ? windowFrames : 1;
  if (busy || inFlight >= limit || !latest || !canvas || !context) return;
  if (format === 'h264') {
    if (!encoder || encoder.state !== 'configured') return;
    // A camera faster than the computer's rate gives every other picture.
    const now = performance.now();
    const interval = intervalUs / 1000;
    if (now < nextH264 - interval / 4) return;
    nextH264 = Math.max(nextH264 + interval, now + interval / 2);
  }
  const picture = latest;
  latest = null;
  busy = true;
  const encoding = canvas;
  try {
    drawPicture(context, picture);
  } catch {
    // A picture from a camera that is going away can have a closed backing surface.
    busy = false;
    return;
  }
  try {
    if (format === 'h264' && encoder) {
      const frame = new VideoFrame(encoding, { timestamp });
      timestamp += intervalUs;
      const now = performance.now();
      const keyFrame = !dependentFrames || wantKey || now - lastKey >= keyEveryMs;
      if (keyFrame) {
        wantKey = false;
        lastKey = now;
      }
      try {
        encoder.encode(frame, { keyFrame });
      } finally {
        frame.close();
      }
      return;
    }
    if (format === 'yuyv') {
      const image = context.getImageData(0, 0, encoding.width, encoding.height);
      send(toYuyv(image.data, encoding.width, encoding.height));
      return;
    }
  } catch {
    if (format === 'h264') failH264();
    else busy = false;
  }
}

function stop() {
  clearInterval(timer);
  clearTimeout(jpegTimer);
  jpegTimer = undefined;
  blockedSince = 0;
  networkShare = 1;
  busy = false;
  nextJpeg = 0;
  timer = undefined;
  canvas = null;
  context = null;
  if (encoder && encoder.state !== 'closed') encoder.close();
  encoder = null;
  parameterSets = null;
  wantKey = true;
  nextH264 = 0;
  release(latest);
  latest = null;
}

self.onmessage = (event: MessageEvent<EncoderIn>) => {
  const message = event.data;
  switch (message.type) {
    case 'start': {
      stop();
      generation = message.generation;
      format = message.format;
      canvas = new OffscreenCanvas(message.width, message.height);
      context = canvas.getContext('2d', { alpha: false, willReadFrequently: format === 'yuyv' });
      quality = message.quality;
      jpegQuality = quality;
      intervalUs = Math.round(message.intervalMs * 1000);
      timestamp = 0;
      if (format !== 'mjpeg') timer = setInterval(encodeOtherFormat, message.intervalMs);
      if (format === 'h264') void startH264(canvas, Math.round(1000 / message.intervalMs));
      break;
    }
    case 'stop':
      stop();
      break;
    case 'picture':
      if (!canvas) {
        release(message.picture);
        break;
      }
      release(latest);
      latest = message.picture;
      void pumpJpeg();
      if (format === 'h264') encodeOtherFormat();
      break;
    case 'window':
      windowFrames = message.frames;
      void pumpJpeg();
      break;
    case 'ack':
      inFlight = Math.max(0, inFlight - 1);
      void pumpJpeg();
      if (format === 'h264') encodeOtherFormat();
      break;
    case 'key':
      dependentFrames = true;
      wantKey = true;
      break;
  }
};
