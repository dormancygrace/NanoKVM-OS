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
  return {
    backend,
    high:
      quality === null ? !mode && (legacy === 'canvas' || legacy === 'webgl') : quality === 'high'
  };
}

export function candidates(transport: Transport, { backend, high, gpu }: Settings): Backend[] {
  if (transport === 'image') return ['native'];
  const base: Backend[] = transport === 'video' ? ['native'] : ['canvas'];
  if (
    (backend === 'native' && transport === 'video') ||
    ((backend === 'auto' || backend === 'native') && !high)
  )
    return base;
  const fallback: Backend[] = transport === 'video' ? ['canvas', 'native'] : ['canvas'];
  if (gpu === false && !high && backend !== 'canvas') return base;
  if (backend === 'canvas' || gpu === false) return fallback;
  if (backend === 'webgl') return ['webgl', ...fallback];
  return ['webgpu', 'webgl', ...fallback];
}
