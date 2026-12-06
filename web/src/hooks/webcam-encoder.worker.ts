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
      format: WebcamFormat;
      width: number;
      height: number;
      intervalMs: number;
      quality: number;
    }
  | { type: 'stop' }
  | { type: 'picture'; picture: VideoFrame | ImageBitmap }
  | { type: 'ack' };

export type EncoderOut = { type: 'frame'; data: ArrayBuffer } | { type: 'unsupported' };

let format: WebcamFormat = 'mjpeg';
let canvas: OffscreenCanvas | null = null;
let context: OffscreenCanvasRenderingContext2D | null = null;
let quality = 0.8;
let timer: ReturnType<typeof setInterval> | undefined;
let latest: VideoFrame | ImageBitmap | null = null;
let fresh = false;
let acked = true;
let encoder: VideoEncoder | null = null;
let timestamp = 0;
let intervalUs = 33333;
// SPS and PPS of the last access unit that had them, for one that has not.
let parameterSets: Uint8Array | null = null;

function release(picture: VideoFrame | ImageBitmap | null) {
  picture?.close();
}

function send(data: ArrayBuffer) {
  const out: EncoderOut = { type: 'frame', data };
  self.postMessage(out, { transfer: [data] });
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

// Every frame stands alone for the computer: an IDR picture with its SPS and PPS.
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

async function startH264(width: number, height: number, fps: number) {
  // All-intra: a frame never needs the one before it. Within the 4 MB/s of
  // the link at the frame rate, at most 24 Mbit/s.
  const bitrate = Math.min(24_000_000, Math.round(width * height * fps * 0.5));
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
    const support = await VideoEncoder.isConfigSupported(config).catch(() => null);
    if (!support?.supported) continue;
    const created = new VideoEncoder({
      output: (chunk) => {
        if (encoder !== created) return;
        const data = new Uint8Array(chunk.byteLength);
        chunk.copyTo(data);
        const unit = withParameterSets(data);
        send(unit.buffer as ArrayBuffer);
      },
      error: () => {
        if (encoder === created) acked = true;
      }
    });
    created.configure(config);
    return created;
  }
  self.postMessage({ type: 'unsupported' } satisfies EncoderOut);
  return null;
}

async function tick() {
  if (!acked || !fresh || !latest || !canvas || !context) return;
  if (format === 'h264' && (!encoder || encoder.state !== 'configured')) return;
  const picture = latest;
  const sw = 'displayWidth' in picture ? picture.displayWidth : picture.width;
  const sh = 'displayHeight' in picture ? picture.displayHeight : picture.height;
  if (!sw || !sh) return;
  acked = false;
  fresh = false;
  context.drawImage(
    picture,
    ...cover(sw, sh, canvas.width, canvas.height),
    0,
    0,
    canvas.width,
    canvas.height
  );
  const encoding = canvas;
  try {
    if (format === 'h264' && encoder) {
      const frame = new VideoFrame(encoding, { timestamp });
      timestamp += intervalUs;
      encoder.encode(frame, { keyFrame: true });
      frame.close();
      return;
    }
    if (format === 'yuyv') {
      const image = context.getImageData(0, 0, encoding.width, encoding.height);
      send(toYuyv(image.data, encoding.width, encoding.height));
      return;
    }
    const blob = await encoding.convertToBlob({ type: 'image/jpeg', quality });
    if (encoding !== canvas) return;
    const data = await blob.arrayBuffer();
    if (encoding !== canvas) return;
    send(data);
  } catch {
    if (encoding === canvas) acked = true;
  }
}

function stop() {
  clearInterval(timer);
  timer = undefined;
  canvas = null;
  context = null;
  if (encoder && encoder.state !== 'closed') encoder.close();
  encoder = null;
  parameterSets = null;
  release(latest);
  latest = null;
  fresh = false;
  acked = true;
}

self.onmessage = (event: MessageEvent<EncoderIn>) => {
  const message = event.data;
  switch (message.type) {
    case 'start': {
      stop();
      format = message.format;
      canvas = new OffscreenCanvas(message.width, message.height);
      context = canvas.getContext('2d', { alpha: false, willReadFrequently: format === 'yuyv' });
      quality = message.quality;
      intervalUs = Math.round(message.intervalMs * 1000);
      timestamp = 0;
      const started = canvas;
      if (format === 'h264') {
        const fps = Math.round(1000 / message.intervalMs);
        void startH264(message.width, message.height, fps).then((created) => {
          if (canvas === started) encoder = created;
          else created?.close();
        });
      }
      timer = setInterval(() => void tick(), message.intervalMs);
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
      fresh = true;
      break;
    case 'ack':
      acked = true;
      break;
  }
};
