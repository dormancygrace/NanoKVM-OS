import { computeDownscaleSize, type TargetSize } from './display-size';
import { candidates, type Settings, type Status, type Transport } from './render-policy';
import { createGl } from './webgl';
import { createGpu } from './webgpu';

export type { Settings, Status } from './render-policy';
export type Tile = {
  tile: { x: number; y: number; width: number; height: number };
  bitmap: ImageBitmap;
};
export type Source = VideoFrame | HTMLVideoElement | HTMLCanvasElement | OffscreenCanvas;
export type Surface = HTMLCanvasElement | OffscreenCanvas;
// Tile bitmaps are separate images. A row range is part of the source
// canvas itself, in physical pixels, and spans its entire width.
type Damage = readonly Tile[] | { y: number; height: number };
export interface Renderer {
  draw(source: Source, size: TargetSize, target: TargetSize, damage?: Damage): void;
  dispose(): void;
}

function canvasRenderer(canvas: Surface, high: boolean): Renderer {
  const ctx = canvas.getContext('2d', { alpha: false, desynchronized: true }) as
    CanvasRenderingContext2D | OffscreenCanvasRenderingContext2D | null;
  if (!ctx) throw Error('2D context unavailable');
  return {
    draw(source, _, target) {
      if (ctx.isContextLost?.()) throw Error('2D context lost');
      ctx.imageSmoothingQuality = high ? 'high' : 'low';
      ctx.drawImage(source, 0, 0, target.width, target.height);
    },
    dispose() {}
  };
}

// A source is borrowed through submit only. The caller retains the last image for
// a static redraw. Each attempt gets a fresh context, including after async loss.
export class Presentation {
  private generation = 0;
  private renderer?: Renderer;
  private surface?: Surface;
  private reason?: string;
  private remaining: ReturnType<typeof candidates>;
  private timer?: ReturnType<typeof setTimeout>;
  constructor(
    private transport: Transport,
    private settings: Settings,
    private makeSurface: () => Surface,
    private ready: (surface: Surface | undefined, status: Status) => void,
    private redraw: () => void
  ) {
    this.remaining = candidates(transport, settings);
  }
  start() {
    const backend = this.remaining.shift();
    if (!backend) return;
    const id = ++this.generation;
    const fail = (error: unknown) => {
      if (id !== this.generation) return;
      this.dispose();
      this.reason = [
        this.reason,
        backend + ' — ' + (error instanceof Error ? error.message : String(error))
      ]
        .filter(Boolean)
        .join(', ');
      if (this.remaining.length) this.start();
      else {
        this.ready(undefined, {
          backend: this.transport === 'video' ? 'native' : 'canvas',
          reason: this.reason
        });
        this.redraw();
      }
    };
    this.fail = fail;
    const activate = (surface?: Surface, renderer?: Renderer) => {
      if (id !== this.generation) {
        renderer?.dispose();
        return;
      }
      clearTimeout(this.timer);
      this.renderer = renderer;
      this.surface = surface;
      this.ready(surface, { backend, reason: this.reason });
      this.redraw();
    };
    try {
      // The existing source is itself a complete fallback surface.
      if (
        backend === 'native' ||
        (backend === 'canvas' && this.transport !== 'video' && !this.settings.high)
      ) {
        activate();
        return;
      }
      const surface = this.makeSurface();
      if (backend === 'webgpu') {
        this.timer = setTimeout(() => fail('initialization timeout'), 4000);
        void createGpu(surface, this.settings.high, this.transport, fail)
          .then((r) => activate(surface, r))
          .catch(fail);
      } else
        activate(
          surface,
          backend === 'webgl'
            ? createGl(surface, this.settings.high, this.transport, fail)
            : canvasRenderer(surface, this.settings.high)
        );
    } catch (error) {
      fail(error);
    }
  }
  private fail: (error: unknown) => void = () => {};
  get active() {
    return !!this.renderer;
  }
  submit(source: Source, size: TargetSize, display: TargetSize, damage?: Damage) {
    const surface = this.surface;
    if (!surface || !this.renderer) return;
    try {
      const target = computeDownscaleSize(size.width, size.height, display.width, display.height);
      if (surface.width !== target.width) surface.width = target.width;
      if (surface.height !== target.height) surface.height = target.height;
      this.renderer.draw(source, size, target, damage);
      return surface;
    } catch (error) {
      const fail = this.fail;
      queueMicrotask(() => fail(error));
    }
  }
  dispose() {
    ++this.generation;
    clearTimeout(this.timer);
    this.renderer?.dispose();
    this.renderer = undefined;
    this.surface = undefined;
  }
}
