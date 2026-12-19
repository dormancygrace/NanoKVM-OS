// Shared policy, separate devices: video can live in a worker and the
// lifetime of a terminal is independent of the video surface.
export async function requestGpuDevice() {
  if (!globalThis.isSecureContext || !navigator.gpu)
    throw Error('WebGPU unavailable in this context');
  const adapter = await navigator.gpu.requestAdapter();
  if (
    !adapter ||
    adapter.info?.isFallbackAdapter ||
    /swiftshader|llvmpipe|software/i.test(adapter.info?.description ?? '')
  )
    throw Error('no hardware adapter');
  return adapter.requestDevice();
}
