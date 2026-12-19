import { FitAddon, init, Terminal } from 'ghostty-web';
import { getDefaultStore } from 'jotai';

import { terminalRendererAtom, terminalStatusAtom } from '@/jotai/graphics';
import { Presentation } from '@/pages/desktop/screen/renderer';

import type { ConsoleEngine } from './engine';

// Ghostty paints the complete terminal, including selection and cursor, on
// its input canvas. Present only when it paints. Keep that canvas in place
// for hit testing and immediate recovery after GPU loss.
function present(terminal: Terminal, source: HTMLCanvasElement) {
  const store = getDefaultStore();
  let presentation: Presentation;
  let output: HTMLCanvasElement | undefined;
  function draw(rows?: { start: number; end: number }) {
    if (!presentation.active) return;
    // Include adjacent pixels at fractional DPR. The first draw and any
    // resize always upload the full source, even for a one-row cursor blink.
    const line = source.height / terminal.rows;
    const y = rows ? Math.max(0, Math.floor(rows.start * line) - 1) : 0;
    const bottom = rows
      ? Math.min(source.height, Math.ceil((rows.end + 1) * line) + 1)
      : source.height;
    const damage = bottom > y && bottom - y < source.height ? { y, height: bottom - y } : undefined;
    const surface = presentation.submit(source, source, source, damage);
    if (!(surface instanceof HTMLCanvasElement)) return;
    if (surface !== output) {
      output = surface;
      output.style.cssText = 'position:absolute;inset:0;pointer-events:none';
      output.setAttribute('aria-hidden', 'true');
      source.after(output);
    }
    output.style.width = source.style.width;
    output.style.height = source.style.height;
  }
  function clear() {
    output?.remove();
    output = undefined;
  }
  function apply() {
    presentation?.dispose();
    clear();
    const preference = store.get(terminalRendererAtom);
    presentation = new Presentation(
      'tiles',
      { backend: preference === 'dom' ? 'canvas' : preference, high: false },
      () => document.createElement('canvas'),
      (_, { backend, reason }) => {
        clear();
        if (backend !== 'native')
          store.set(terminalStatusAtom, { engine: 'ghostty', backend, reason });
      },
      draw
    );
    store.set(terminalStatusAtom, { engine: 'ghostty', backend: 'canvas' });
    presentation.start();
  }
  const unsubscribe = store.sub(terminalRendererAtom, apply);
  apply();
  const paint = terminal.onRender(draw);
  return () => {
    unsubscribe();
    paint.dispose();
    presentation.dispose();
    clear();
    store.set(terminalStatusAtom, null);
  };
}

// Ghostty exposes native OSC boundaries instead of xterm's handler registry.
// Bound the capture even for arbitrarily long titles and clipboard payloads.
function serialWriter(terminal: Terminal, handler: (data: string) => boolean) {
  let payload: string | undefined;
  return (data: Uint8Array) => {
    while (data.length) {
      const { consumed, reached, end } = terminal.writeUntil(data, ['osc-start', 'osc-end']);
      const length = consumed - Number(reached.includes('osc-end'));
      if (payload !== undefined) {
        payload =
          payload.length + length <= 64
            ? payload + String.fromCharCode(...data.subarray(0, length))
            : undefined;
      }
      if (reached.includes('osc-end')) {
        if (payload?.startsWith('777;') && (end === 'bel' || end === 'st_esc' || end === 'st_c1'))
          handler(payload.slice(4));
        payload = undefined;
      }
      if (reached.includes('osc-start')) payload = '';
      data = data.subarray(consumed);
    }
  };
}

function open(element: HTMLElement, refit: () => void): ConsoleEngine {
  const terminal = new Terminal({
    cursorBlink: true,
    scrollback: 1000,
    // Match the xterm.js 6 ANSI palette used by existing sessions.
    theme: {
      background: '#000000',
      foreground: '#ffffff',
      black: '#2e3436',
      red: '#cc0000',
      green: '#4e9a06',
      yellow: '#c4a000',
      blue: '#3465a4',
      magenta: '#75507b',
      cyan: '#06989a',
      white: '#d3d7cf',
      brightBlack: '#555753',
      brightRed: '#ef2929',
      brightGreen: '#8ae234',
      brightYellow: '#fce94f',
      brightBlue: '#729fcf',
      brightMagenta: '#ad7fa8',
      brightCyan: '#34e2e2',
      brightWhite: '#eeeeec'
    }
  });
  const fit = new FitAddon();
  let serial: ReturnType<typeof serialWriter> | undefined;
  try {
    terminal.loadAddon(fit);
    terminal.open(element);
    fit.fit();
    const canvas = terminal.renderer?.getCanvas();
    if (!canvas) throw Error('Canvas unavailable');
    terminal.onFontMetricsChange(refit);
    const release = present(terminal, canvas);
    return {
      terminal,
      fit: () => fit.fit(),
      onResizeRequest(handler) {
        serial = serialWriter(terminal, handler);
        return {
          dispose() {
            serial = undefined;
          }
        };
      },
      write(data, processed) {
        // The VT parser delivers replies synchronously. The library's write
        // callback waits for animation frames, which can stall in hidden tabs
        // and mix replies from adjacent replay chunks.
        if (serial) serial(data);
        else terminal.write(data);
        processed?.();
      },
      // Only a synchronous write has a pending shell chunk. All other
      // input, including paste and IME commits, passes straight through.
      onData: (listener) => terminal.onData((data) => listener(data, false)),
      dispose() {
        release();
        terminal.dispose();
      }
    };
  } catch (error) {
    terminal.dispose();
    throw error;
  }
}

// Concurrent mounts share compilation. Failed attempts can retry later.
let loading: Promise<void> | undefined;
export async function loadGhostty() {
  loading ??= init().finally(() => {
    loading = undefined;
  });
  await loading;
  return open;
}
