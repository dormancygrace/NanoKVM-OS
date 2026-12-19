type GpuBackend = 'webgpu' | 'webgl';

// Both players and terminals consume the same ordered list. The caller
// supplies its own non-GPU renderers when this list is exhausted.
export function gpuOrder(preference: 'auto' | GpuBackend): GpuBackend[] {
  return preference === 'webgl' ? ['webgl'] : ['webgpu', 'webgl'];
}
