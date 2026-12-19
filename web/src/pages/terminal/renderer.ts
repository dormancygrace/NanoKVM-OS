import { WebglAddon } from '@xterm/addon-webgl';
import type { Terminal } from '@xterm/xterm';
import { getDefaultStore } from 'jotai';

import { terminalRendererAtom, terminalStatusAtom } from '@/jotai/graphics';

// Only exchange the renderer. Keep the PTY, scrollback, input and fit addon.
export function bindRenderer(terminal: Terminal, refit: () => void) {
  const store = getDefaultStore();
  let active: WebglAddon | undefined;
  function apply() {
    active?.dispose();
    active = undefined;
    if (store.get(terminalRendererAtom) === 'dom') {
      store.set(terminalStatusAtom, { backend: 'dom' });
    } else {
      let pending: WebglAddon | undefined;
      try {
        const addon = new WebglAddon();
        addon.onContextLoss(() => {
          if (active !== addon) return;
          active = undefined;
          addon.dispose();
          store.set(terminalStatusAtom, { backend: 'dom', reason: 'WebGL2 context lost' });
          refit();
        });
        pending = addon;
        terminal.loadAddon(addon);
        active = addon;
        store.set(terminalStatusAtom, { backend: 'webgl' });
      } catch (error) {
        pending?.dispose();
        store.set(terminalStatusAtom, { backend: 'dom', reason: String(error) });
      }
    }
    refit();
  }
  const unsubscribe = store.sub(terminalRendererAtom, apply);
  apply();
  return () => {
    unsubscribe();
    active?.dispose();
    active = undefined;
    store.set(terminalStatusAtom, null);
  };
}
