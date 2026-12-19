import { FitAddon } from '@xterm/addon-fit';
import { Terminal } from '@xterm/xterm';

import { bindRenderer } from './renderer';

type Subscription = { dispose(): void };

export interface ConsoleEngine {
  terminal: Pick<Terminal, 'cols' | 'rows' | 'reset' | 'writeln' | 'onKey' | 'onBinary'>;
  fit(): void;
  write(data: Uint8Array, processed?: () => void): void;
  onData(listener: (data: string, fromUser: boolean) => void): Subscription;
  onResizeRequest(handler: (data: string) => boolean): Subscription;
  dispose(): void;
}

function openXterm(element: HTMLElement, refit: () => void, reason?: string): ConsoleEngine {
  const terminal = new Terminal({ cursorBlink: true });
  const fit = new FitAddon();
  terminal.loadAddon(fit);
  terminal.open(element);
  const release = bindRenderer(terminal, refit, reason);
  return {
    terminal,
    fit: () => fit.fit(),
    write: (data, processed) => terminal.write(data, processed),
    onResizeRequest: (handler) => terminal.parser.registerOscHandler(777, handler),
    onData(listener) {
      // xterm parses asynchronously. Its core marks typing, paste, IME and
      // mouse input immediately before onData, even during shell replay.
      const core = (
        terminal as unknown as {
          _core: { coreService: { onUserInput(listener: () => void): Subscription } };
        }
      )._core.coreService;
      let user = false;
      const mark = core.onUserInput(() => {
        user = true;
      });
      const input = terminal.onData((data) => {
        const fromUser = user || (window as { event?: Event }).event instanceof FocusEvent;
        user = false;
        listener(data, fromUser);
      });
      return {
        dispose() {
          mark.dispose();
          input.dispose();
        }
      };
    },
    dispose() {
      release();
      terminal.dispose();
    }
  };
}

type Open = (element: HTMLElement, refit: () => void) => ConsoleEngine;

// Resolve the factory before touching the DOM. A tab can close or switch
// ports while WASM is loading, including during the timeout fallback.
export async function loadEngine(useXterm: boolean): Promise<Open> {
  if (useXterm) return openXterm;

  function fallback(error: unknown): Open {
    // WASM load errors can contain the entire data URL.
    const detail = String(error).split('data:')[0].slice(0, 160);
    return (element, refit) => openXterm(element, refit, 'Ghostty — ' + detail);
  }

  let timer: ReturnType<typeof setTimeout> | undefined;
  try {
    const open = await Promise.race([
      import('./ghostty').then((module) => module.loadGhostty()),
      new Promise<never>((_, reject) => {
        timer = setTimeout(() => reject(Error('initialization timeout')), 8000);
      })
    ]);
    return (element, refit) => {
      try {
        return open(element, refit);
      } catch (error) {
        return fallback(error)(element, refit);
      }
    };
  } catch (error) {
    return fallback(error);
  } finally {
    clearTimeout(timer);
  }
}
