import { atom } from 'jotai';

// The desktop, shell and serial console can run in separate tabs. Preserve
// the original unquoted video preference values for existing installations.
export function browserPreference(key: string) {
  const read = () => localStorage.getItem(key);
  const value = atom(read());
  value.onMount = (set) => {
    const sync = (event: StorageEvent) => {
      if (event.key === null || event.key === key) set(read());
    };
    window.addEventListener('storage', sync);
    set(read());
    return () => window.removeEventListener('storage', sync);
  };
  return atom(
    (get) => get(value),
    (get, set, next: string) => {
      if (get(value) === next) return;
      localStorage.setItem(key, next);
      set(value, next);
    }
  );
}

const acceleration = browserPreference('nano-kvm-gpu');
export const accelerationAtom = atom(
  (get) => get(acceleration) !== 'off',
  (_, set, on: boolean) => set(acceleration, on ? 'on' : 'off')
);
export type TerminalBackend = 'auto' | 'webgpu' | 'webgl' | 'dom';
const terminal = browserPreference('nano-kvm-terminal-renderer');
export const terminalPreferenceAtom = atom(
  (get) => {
    const name = get(terminal);
    return name === 'webgpu' || name === 'webgl' || name === 'dom' ? name : 'auto';
  },
  (_, set, name: TerminalBackend) => set(terminal, name)
);
export const terminalRendererAtom = atom((get) =>
  get(accelerationAtom) ? get(terminalPreferenceAtom) : 'dom'
);
type Engine = 'auto' | 'ghostty' | 'xterm';
const engine = browserPreference('nano-kvm-terminal-engine');
export const terminalEngineAtom = atom(
  (get) => {
    const name = get(engine);
    return name === 'ghostty' || name === 'xterm' ? name : 'auto';
  },
  (_, set, name: Engine) => set(engine, name)
);
// Preserve an explicit DOM choice, including preferences saved before
// the engine selector existed. Disabling acceleration alone keeps Ghostty.
export const useXtermAtom = atom((get) => {
  const selected = get(terminalEngineAtom);
  return selected === 'xterm' || (selected === 'auto' && get(terminalPreferenceAtom) === 'dom');
});
export type TerminalStatus = {
  engine: Exclude<Engine, 'auto'>;
  backend: Exclude<TerminalBackend, 'auto'> | 'canvas';
  reason?: string;
};
export const terminalStatusAtom = atom<TerminalStatus | null>(null);
