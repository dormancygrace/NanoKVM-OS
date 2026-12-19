import type { TargetSize } from './display-size';
import { candidates } from './render-policy';
import { Presentation, type Settings, type Status } from './renderer';

// Keep at most one decoder surface. On an idle desktop detach the last picture
// so Frame Detect can remain silent indefinitely without pinning a decoder slot.
export class DirectOutput {
  private last?: VideoFrame;
  private idle?: OffscreenCanvas;
  private timer?: ReturnType<typeof setTimeout>;
  private encoding?: Promise<Blob>;
  private presentation?: Presentation;
  private bitmap: ImageBitmapRenderingContext | null;
  private ctx: OffscreenCanvasRenderingContext2D | null;
  private scratch?: OffscreenCanvas;
  private hasFrame = false;
  constructor(
    private canvas: OffscreenCanvas,
    settings: Settings,
    private display: TargetSize,
    private report: (status: Status) => void,
    private refresh?: () => void
  ) {
    try {
      this.bitmap =
        settings.high || candidates('direct', settings)[0] !== 'canvas'
          ? canvas.getContext('bitmaprenderer')
          : null;
    } catch {
      this.bitmap = null;
    }
    this.ctx = this.bitmap ? null : canvas.getContext('2d', { alpha: false, desynchronized: true });
    if (!this.bitmap && !this.ctx) throw Error('no output context');
    this.canvas.addEventListener('contextrestored', this.restore);
    this.configure(settings);
  }
  private restore = () => {
    if (this.last || this.idle) this.redraw();
    else this.refresh?.();
  };
  configure(settings: Settings) {
    this.presentation?.dispose();
    this.presentation = new Presentation(
      'direct',
      settings,
      () => new OffscreenCanvas(1, 1),
      (_, status) => this.report(status),
      () => this.redraw()
    );
    this.presentation.start();
  }
  resize(size: TargetSize) {
    this.display = size;
    if (this.presentation?.active) this.redraw();
  }
  private redraw() {
    if (!this.hasFrame) return;
    if (this.last) {
      this.paint(this.last, true);
      return;
    }
    const source = this.idle ?? this.canvas;
    if (source === this.canvas && !this.presentation?.active) return;
    const frame = new VideoFrame(source, { timestamp: 0 });
    try {
      this.paint(frame, true);
    } finally {
      frame.close();
    }
  }
  private detach(frame: VideoFrame) {
    const surface = new OffscreenCanvas(frame.displayWidth, frame.displayHeight);
    const ctx = surface.getContext('2d', { alpha: false });
    if (!ctx) throw Error('snapshot unavailable');
    ctx.drawImage(frame, 0, 0);
    return surface;
  }
  paint(frame: VideoFrame, redraw = false) {
    if (this.ctx?.isContextLost?.()) return false;
    const size = { width: frame.displayWidth, height: frame.displayHeight };
    let rendered = this.presentation?.submit(frame, size, this.display) as
      OffscreenCanvas | undefined;
    try {
      this.present(frame, rendered, size);
    } catch (error) {
      if (!rendered) throw error;
      this.presentation?.dispose();
      this.report({ backend: 'canvas', reason: 'presentation transfer failed' });
      this.present(frame, undefined, size);
      rendered = undefined;
    }

    this.hasFrame = true;
    // Resizing must not extend the decoder lease or re-snapshot a static frame.
    if (redraw && rendered && (this.last || this.idle)) return true;
    const next = rendered ? frame.clone() : undefined;
    this.last?.close();
    this.last = next;
    this.idle = undefined;
    clearTimeout(this.timer);
    if (next)
      this.timer = setTimeout(() => {
        try {
          this.idle = this.detach(next);
        } catch {
          this.presentation?.dispose();
          this.paint(next);
          this.report({ backend: 'canvas', reason: 'snapshot unavailable' });
          return;
        } finally {
          if (this.last === next) {
            next.close();
            this.last = undefined;
          }
        }
      }, 350);
    return true;
  }
  private present(frame: VideoFrame, rendered: OffscreenCanvas | undefined, size: TargetSize) {
    const { width, height } = rendered ?? size;
    if (this.canvas.width !== width) this.canvas.width = width;
    if (this.canvas.height !== height) this.canvas.height = height;
    if (this.bitmap) {
      let surface = rendered;
      if (!surface) {
        if (!this.scratch || this.scratch.width !== width || this.scratch.height !== height)
          this.scratch = new OffscreenCanvas(width, height);
        const ctx = this.scratch.getContext('2d', { alpha: false });
        if (!ctx) throw Error('no fallback context');
        ctx.drawImage(frame, 0, 0);
        surface = this.scratch;
      }
      const image = surface.transferToImageBitmap();
      try {
        this.bitmap.transferFromImageBitmap(image);
      } catch (error) {
        image.close();
        throw error;
      }
    } else this.ctx!.drawImage(rendered ?? frame, 0, 0, width, height);
  }
  capture() {
    if (!this.hasFrame) throw Error('no frame');
    if (!this.encoding) {
      const source = this.last ? this.detach(this.last) : (this.idle ?? this.canvas);
      this.encoding = source.convertToBlob({ type: 'image/png' }).finally(() => {
        this.encoding = undefined;
      });
    }
    return this.encoding;
  }
  dispose() {
    clearTimeout(this.timer);
    this.last?.close();
    this.last = undefined;
    this.idle = undefined;
    this.canvas.removeEventListener('contextrestored', this.restore);
    this.presentation?.dispose();
  }
}
