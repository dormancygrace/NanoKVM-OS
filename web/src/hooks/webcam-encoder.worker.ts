// The JPEG encoder of the webcam for the computer (useUsbWebcam). It keeps the
// newest camera picture the page hands over and encodes one at the rate the
// computer chose, as soon as the previous frame is through. A worker, because
// a page encodes canvases only when it gets to render, about once a second
// while its window is covered or another tab is in front.

export type EncoderIn =
  | { type: 'start'; width: number; height: number; intervalMs: number; quality: number }
  | { type: 'stop' }
  | { type: 'picture'; picture: VideoFrame | ImageBitmap }
  | { type: 'ack' };

export type EncoderOut = { type: 'jpeg'; data: ArrayBuffer };

let canvas: OffscreenCanvas | null = null;
let context: OffscreenCanvasRenderingContext2D | null = null;
let quality = 0.8;
let timer: ReturnType<typeof setInterval> | undefined;
let latest: VideoFrame | ImageBitmap | null = null;
let fresh = false;
let acked = true;

function release(picture: VideoFrame | ImageBitmap | null) {
  picture?.close();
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

async function tick() {
  if (!acked || !fresh || !latest || !canvas || !context) return;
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
    const blob = await encoding.convertToBlob({ type: 'image/jpeg', quality });
    if (encoding !== canvas) return;
    const data = await blob.arrayBuffer();
    if (encoding !== canvas) return;
    const out: EncoderOut = { type: 'jpeg', data };
    self.postMessage(out, { transfer: [data] });
  } catch {
    if (encoding === canvas) acked = true;
  }
}

function stop() {
  clearInterval(timer);
  timer = undefined;
  canvas = null;
  context = null;
  release(latest);
  latest = null;
  fresh = false;
  acked = true;
}

self.onmessage = (event: MessageEvent<EncoderIn>) => {
  const message = event.data;
  switch (message.type) {
    case 'start':
      stop();
      canvas = new OffscreenCanvas(message.width, message.height);
      context = canvas.getContext('2d', { alpha: false });
      quality = message.quality;
      timer = setInterval(() => void tick(), message.intervalMs);
      break;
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
