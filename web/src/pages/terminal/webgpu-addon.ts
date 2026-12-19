import type { IBufferCell, IBufferLine, ITerminalAddon, Terminal } from '@xterm/xterm';

import { requestGpuDevice } from '@/lib/gpu-device';

import { glyph, makeGrid, makePipeline } from './glyph-grid';

type Color = { rgba: number };
type Palette = { foreground: Color; background: Color; ansi: Color[] };

// xterm 6 has no public renderer registration API. Keep this bridge in one
// place, like @xterm/addon-webgl. xterm still owns metrics, selection,
// composition, cursor blink and rows that need shaping or decorations.
interface DomRenderer {
  dimensions: { css: { canvas: { width: number; height: number } } };
  renderRows(start: number, end: number): void;
  handleSelectionChanged(
    start: [number, number] | undefined,
    end: [number, number] | undefined,
    column: boolean
  ): void;
}
interface Core {
  _themeService: { colors: Palette };
  _createRenderer(): DomRenderer;
  _renderService: {
    setRenderer(renderer: DomRenderer): void;
    handleResize(cols: number, rows: number): void;
  };
}

function encode(
  line: IBufferLine,
  cell: IBufferCell,
  colors: Palette,
  cells: Uint32Array,
  offset: number,
  cols: number
) {
  for (let x = 0; x < cols; x++) {
    if (!line.getCell(x, cell) || cell.getWidth() !== 1) return false;
    const slot = glyph(cell.getCode());
    if (!slot || cell.getChars().length > 1) return false;
    let fg = colors.foreground.rgba >>> 8,
      bg = colors.background.rgba >>> 8;
    if (!cell.isAttributeDefault()) {
      if (
        cell.isBold() ||
        cell.isDim() ||
        cell.isItalic() ||
        cell.isUnderline() ||
        cell.isBlink() ||
        cell.isInvisible() ||
        cell.isOverline() ||
        cell.isStrikethrough() ||
        cell.isInverse()
      )
        return false;
      if (cell.isFgPalette()) fg = colors.ansi[cell.getFgColor()].rgba >>> 8;
      else if (cell.isFgRGB()) fg = cell.getFgColor();
      if (cell.isBgPalette()) bg = colors.ansi[cell.getBgColor()].rgba >>> 8;
      else if (cell.isBgRGB()) bg = cell.getBgColor();
    }
    cells[offset++] = slot;
    cells[offset++] = fg;
    cells[offset++] = bg;
  }
  return true;
}

export async function createTerminalGpu(
  signal: AbortSignal,
  fail: (error: unknown) => void
): Promise<ITerminalAddon> {
  const device = await requestGpuDevice();
  const destroy = () => device.destroy();
  if (signal.aborted) {
    destroy();
    throw Error('Cancelled');
  }
  signal.addEventListener('abort', destroy, { once: true });
  const format = navigator.gpu.getPreferredCanvasFormat();
  let pipeline: GPURenderPipeline;
  try {
    pipeline = await makePipeline(device, format);
    signal.throwIfAborted();
  } catch (error) {
    destroy();
    throw error;
  } finally {
    signal.removeEventListener('abort', destroy);
  }
  let disposed = false;
  let restore: (() => void) | undefined;
  let grid: ReturnType<typeof makeGrid> | undefined;
  const canvas = document.createElement('canvas');
  canvas.style.cssText = 'pointer-events:none;width:100%;height:100%';
  canvas.setAttribute('aria-hidden', 'true');
  const context = canvas.getContext('webgpu') as GPUCanvasContext | null;
  if (!context) {
    destroy();
    throw Error('No WebGPU canvas');
  }
  const lost = (reason: unknown) => {
    if (!disposed) fail(reason);
  };
  void device.lost.then((info) => lost(info.message || 'device lost'));
  device.onuncapturederror = (e) => lost(e.error.message);
  return {
    activate(term: Terminal) {
      const core = (term as unknown as { _core: Core })._core;
      const screen = term.element?.querySelector('.xterm-screen');
      if (
        !screen ||
        !core?._createRenderer ||
        !core._themeService?.colors ||
        !core._renderService?.setRenderer
      )
        throw Error('Unsupported xterm renderer API');
      context.configure({ device, format, alphaMode: 'premultiplied' });
      const dom = core._createRenderer();
      const drawDom = dom.renderRows.bind(dom);
      // xterm can replay an empty selection on each scroll. Its DOM handler
      // redraws the entire viewport, even when nothing was selected.
      let selecting = false;
      const selection = dom.handleSelectionChanged.bind(dom);
      dom.handleSelectionChanged = (start, end, column) => {
        if (!selecting && (!start || !end)) return;
        selecting = !!start && !!end;
        selection(start, end, column);
      };
      const domRows = new Set<number>();
      const cell = term.buffer.active.getNullCell();
      let layout = '';
      const render = (start: number, end: number) => {
        const { cols, rows, options } = term;
        const size = dom.dimensions.css.canvas;
        const width = Math.round(size.width * devicePixelRatio),
          height = Math.round(size.height * devicePixelRatio);
        if (!width || !height) {
          layout = '';
          canvas.hidden = true;
          drawDom(start, end);
          for (let y = start; y <= end; y++) domRows.add(y);
          return;
        }
        const font =
          options.fontWeight +
          ' ' +
          (options.fontSize ?? 15) * devicePixelRatio +
          'px ' +
          options.fontFamily;
        const key = [width, height, cols, rows, font].join('/');
        if (!grid || layout !== key) {
          if (
            Math.max(width, height) > device.limits.maxTextureDimension2D ||
            cols * rows * 12 > device.limits.maxBufferSize
          )
            throw Error('Terminal exceeds WebGPU limits');
          layout = key;
          canvas.width = width;
          canvas.height = height;
          grid?.dispose();
          grid = makeGrid(device, pipeline, cols, rows, width, height, font);
          start = 0;
          end = rows - 1;
        }
        start = Math.max(0, start);
        end = Math.min(rows - 1, end);
        if (start > end) return;
        const buffer = term.buffer.active;
        const cursor = buffer.baseY + buffer.cursorY - buffer.viewportY;
        const selected = term.hasSelection();
        const colors = core._themeService.colors;
        for (let y = start; y <= end; y++) {
          const line = buffer.getLine(buffer.viewportY + y);
          const offset = y * cols * 3;
          if (
            selected ||
            y === cursor ||
            !line ||
            !encode(line, cell, colors, grid.cells, offset, cols)
          ) {
            grid.cells.fill(0, offset, offset + cols * 3);
            drawDom(y, y);
            domRows.add(y);
          } else if (domRows.delete(y)) {
            // Drop the old cursor/selection text when this row returns to the GPU.
            rowElements?.[y]?.replaceChildren();
          }
        }
        canvas.hidden = false;
        grid.draw(context, start, end);
      };
      dom.renderRows = (start, end) => {
        try {
          render(start, end);
        } catch (error) {
          canvas.hidden = true;
          drawDom(0, term.rows - 1);
          // Never replace a renderer in the middle of a render service call.
          queueMicrotask(() => lost(error));
        }
      };
      core._renderService.setRenderer(dom);
      const rowElements = screen.querySelector('.xterm-rows')?.children;
      screen.append(canvas);
      restore = () => {
        core._renderService.setRenderer(core._createRenderer());
        core._renderService.handleResize(term.cols, term.rows);
      };
    },
    dispose() {
      if (disposed) return;
      disposed = true;
      canvas.remove();
      context.unconfigure();
      grid?.dispose();
      destroy();
      restore?.();
    }
  };
}
