import { WebglAddon } from '@xterm/addon-webgl';
import type { ITerminalAddon, Terminal } from '@xterm/xterm';
import { getDefaultStore } from 'jotai';

import { gpuOrder } from '@/lib/gpu-order';
import { terminalRendererAtom, terminalStatusAtom, type TerminalStatus } from '@/jotai/graphics';

// Only exchange the renderer. Keep the PTY, scrollback, input and fit addon.
export function bindRenderer(terminal: Terminal, refit: () => void, reason?: string) {
  const store = getDefaultStore();
  let release = () => {};
  function apply() {
    release();
    const preference = store.get(terminalRendererAtom);
    const remaining = preference === 'dom' ? [] : gpuOrder(preference);
    const reasons = reason ? [reason] : [];
    function report(backend: TerminalStatus['backend']) {
      store.set(terminalStatusAtom, {
        engine: 'xterm',
        backend,
        reason: reasons.join(', ') || undefined
      });
      refit();
    }
    function next() {
      const backend = remaining.shift();
      if (!backend) {
        release = () => {};
        report('dom');
        return;
      }
      const controller = new AbortController();
      const { signal } = controller;
      let active: ITerminalAddon | undefined;
      const dispose = () => {
        controller.abort();
        clearTimeout(timer);
        active?.dispose();
      };
      release = dispose;
      const fallback = (error: unknown) => {
        if (signal.aborted) return;
        dispose();
        reasons.push(backend + ' — ' + String(error));
        next();
      };
      const timer =
        backend === 'webgpu'
          ? setTimeout(() => fallback('initialization timeout'), 4000)
          : undefined;
      const activate = (addon: ITerminalAddon) => {
        if (signal.aborted) {
          addon.dispose();
          return;
        }
        clearTimeout(timer);
        active = addon;
        terminal.loadAddon(addon);
        report(backend);
      };
      if (backend === 'webgl') {
        try {
          const addon = new WebglAddon();
          addon.onContextLoss(() => fallback('context lost'));
          activate(addon);
        } catch (error) {
          fallback(error);
        }
        return;
      }
      // Leave DOM usable throughout asynchronous WebGPU startup.
      report('dom');
      void import('./webgpu-addon')
        .then(async (module) => {
          if (!signal.aborted) activate(await module.createTerminalGpu(signal, fallback));
        })
        .catch(fallback);
    }
    next();
  }
  const unsubscribe = store.sub(terminalRendererAtom, apply);
  apply();
  return () => {
    unsubscribe();
    release();
    store.set(terminalStatusAtom, null);
  };
}
