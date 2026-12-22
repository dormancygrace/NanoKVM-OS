import { gpuOrder } from '../../../lib/gpu-order.ts';

export type Backend = 'webgpu' | 'webgl' | 'canvas' | 'native';
export type Settings = { backend: Backend | 'auto'; high: boolean; gpu?: boolean };
export type Transport = 'direct' | 'tiles' | 'video' | 'image';
export type Status = { backend: Backend; reason?: string };
export function readSettings(
  mode: string | null,
  quality: string | null,
  legacy: string | null
): Settings {
  const value = mode ?? legacy;
  const backend =
    value === 'webgpu' || value === 'webgl' || value === 'canvas' || value === 'native'
      ? value
      : 'auto';
  // Nothing saved: high-quality scaling. An older smoothing choice still
  // decides while it is all that is saved.
  return {
    backend,
    high:
      quality === null
        ? legacy === null || (!mode && (legacy === 'canvas' || legacy === 'webgl'))
        : quality === 'high'
  };
}

export function candidates(transport: Transport, { backend, high, gpu }: Settings): Backend[] {
  if (transport === 'image') return ['native'];
  const base: Backend[] = transport === 'video' ? ['native'] : ['canvas'];
  if (backend === 'native' && transport === 'video') return base;
  const fallback: Backend[] = transport === 'video' ? ['canvas', 'native'] : ['canvas'];
  if (backend === 'canvas') return fallback;
  if (gpu === false) return high ? fallback : base;
  // A saved Native choice only applies to sources with a native player.
  return [...gpuOrder(backend === 'native' ? 'auto' : backend), ...fallback];
}
