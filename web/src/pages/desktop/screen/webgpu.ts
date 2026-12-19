import { requestGpuDevice } from '@/lib/gpu-device';

import type { Transport } from './render-policy';
import type { Renderer, Surface } from './renderer';

// TypeScript 6 ships the WebGPU interfaces without the usage namespaces.
declare const GPUBufferUsage: { UNIFORM: number; COPY_DST: number };
declare const GPUTextureUsage: {
  COPY_DST: number;
  RENDER_ATTACHMENT: number;
  TEXTURE_BINDING: number;
};

// Both passes use top-left coordinates and browser-managed sRGB conversion.
// External textures are only valid for the synchronous submission below.
function shader(external: boolean, axis: 'x' | 'y' | 'copy') {
  const sample = external
    ? 'textureSampleBaseClampToEdge(tex, linearSampler, uv)'
    : 'textureSampleLevel(tex, linearSampler, uv, 0.0)';
  return `
 @group(0) @binding(0) var tex: ${external ? 'texture_external' : 'texture_2d<f32>'};
 @group(0) @binding(1) var linearSampler: sampler;
 @group(0) @binding(2) var<uniform> dst: vec2f;
 @vertex fn vertex(@builtin(vertex_index) i:u32)->@builtin(position) vec4f {
 let p=array<vec2f,3>(vec2f(-1,-1),vec2f(3,-1),vec2f(-1,3));
 return vec4f(p[i],0,1);
 }
 fn pixel(uv:vec2f)->vec3f{return ${sample}.rgb;}
 fn mitchell(x:f32)->f32 {
 if(x>=2.0){return 0.0;}
 if(x<1.0){return ((7.0*x-12.0)*x*x+5.3333333)/6.0;}
 return (((-2.3333333*x+12.0)*x-20.0)*x+10.6666667)/6.0;
 }
 @fragment fn fragment(@builtin(position) p:vec4f)->@location(0) vec4f {
 let uv=p.xy/dst;
 ${
   axis === 'copy'
     ? 'return vec4f(pixel(uv),1);'
     : `
 let n=f32(textureDimensions(tex).${axis});
 let scale=max(1.0,n/dst.${axis});
 let radius=min(32.0,2.0*scale);
 let center=uv.${axis}*n-0.5;
 var sum=vec3f(0);
 var weight=0.0;
 for(var i=i32(floor(center-radius));i<=i32(ceil(center+radius));i++){
 let w=mitchell(abs(f32(i)-center)/scale);
 var pos=uv;
 pos.${axis}=(f32(i)+0.5)/n;
 sum+=pixel(pos)*w;
 weight+=w;
 }
 return vec4f(sum/max(weight,0.00001),1);`
 }
 }`;
}

export async function createGpu(
  canvas: Surface,
  high: boolean,
  transport: Transport,
  fail: (error: unknown) => void
): Promise<Renderer> {
  const tiles = transport === 'tiles';
  const device = await requestGpuDevice();
  let disposed = false;
  const lost = (reason: string) => {
    if (!disposed) fail(reason);
  };
  void device.lost.then((info) => lost(info.message || 'device lost'));
  device.onuncapturederror = (e) => lost(e.error.message);
  let configured: GPUCanvasContext | null = null;
  let input: GPUTexture | undefined;
  let mid: GPUTexture | undefined;
  const dispose = () => {
    disposed = true;
    configured?.unconfigure();
    input?.destroy();
    mid?.destroy();
    device.destroy();
  };
  try {
    const context = canvas.getContext('webgpu') as GPUCanvasContext | null;
    if (!context) throw Error('no GPU canvas');
    configured = context;
    device.pushErrorScope('validation');
    const format = navigator.gpu.getPreferredCanvasFormat();
    // An opaque overlay can throttle the video it samples in Chrome. Keep
    // the source composited for WebRTC. The shader still writes alpha 1.
    context.configure({
      device,
      format,
      alphaMode: transport === 'video' ? 'premultiplied' : 'opaque'
    });
    const sampler = device.createSampler({ magFilter: 'linear', minFilter: 'linear' });
    const pipeline = async (axis: 'x' | 'y' | 'copy') => {
      const module = device.createShaderModule({ code: shader(!tiles && axis !== 'y', axis) });
      const program = await device.createRenderPipelineAsync({
        layout: 'auto',
        vertex: { module, entryPoint: 'vertex' },
        fragment: {
          module,
          entryPoint: 'fragment',
          targets: [{ format: axis === 'x' ? 'rgba8unorm' : format }]
        }
      });
      const buffer = device.createBuffer({
        size: 8,
        usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST
      });
      let lastWidth = 0,
        lastHeight = 0;
      let previous: GPUTexture | undefined;
      let cached: GPUBindGroup | undefined;
      return (
        encoder: GPUCommandEncoder,
        src: GPUTexture | GPUExternalTexture,
        out: GPUTexture
      ) => {
        if (lastWidth !== out.width || lastHeight !== out.height) {
          lastWidth = out.width;
          lastHeight = out.height;
          device.queue.writeBuffer(buffer, 0, new Float32Array([lastWidth, lastHeight]));
        }
        const persistent = 'createView' in src;
        let group = previous === src ? cached : undefined;
        if (!group) {
          group = device.createBindGroup({
            layout: program.getBindGroupLayout(0),
            entries: [
              { binding: 0, resource: persistent ? src.createView() : src },
              { binding: 1, resource: sampler },
              { binding: 2, resource: { buffer } }
            ]
          });
          if (persistent) {
            previous = src;
            cached = group;
          }
        }
        const pass = encoder.beginRenderPass({
          colorAttachments: [{ view: out.createView(), loadOp: 'clear', storeOp: 'store' }]
        });
        pass.setPipeline(program);
        pass.setBindGroup(0, group);
        pass.draw(3);
        pass.end();
      };
    };
    const [copy, horizontal, vertical] = await Promise.all([
      pipeline('copy'),
      high ? pipeline('x') : null,
      high ? pipeline('y') : null
    ]);
    const error = await device.popErrorScope();
    if (error) throw Error(error.message);
    const texture = (width: number, height: number) =>
      device.createTexture({
        size: [width, height],
        format: 'rgba8unorm',
        usage:
          GPUTextureUsage.COPY_DST |
          GPUTextureUsage.RENDER_ATTACHMENT |
          GPUTextureUsage.TEXTURE_BINDING
      });
    // Probe progress in batches without blocking playout. A stuck device can
    // keep accepting submissions even before the browser signals device.lost.
    let submissions = 0;
    let pendingSince: number | undefined;
    return {
      dispose,
      draw(source, { width, height }, target, damage) {
        if (Math.max(width, height) > device.limits.maxTextureDimension2D)
          throw Error('texture limit');
        const encoder = device.createCommandEncoder();
        let src: GPUTexture | GPUExternalTexture;
        if (tiles) {
          const full = !input || input.width !== width || input.height !== height;
          if (!input || full) {
            input?.destroy();
            input = texture(width, height);
          }
          if (!full && damage) {
            if ('y' in damage) {
              const origin = { x: 0, y: damage.y };
              device.queue.copyExternalImageToTexture(
                { source: source as HTMLCanvasElement, origin },
                { texture: input, origin },
                [width, damage.height]
              );
            } else {
              for (const { tile, bitmap } of damage)
                device.queue.copyExternalImageToTexture(
                  { source: bitmap },
                  { texture: input, origin: [tile.x, tile.y] },
                  [tile.width, tile.height]
                );
            }
          } else
            device.queue.copyExternalImageToTexture(
              { source: source as HTMLCanvasElement },
              { texture: input },
              [width, height]
            );
          src = input;
        } else
          src = device.importExternalTexture({ source: source as VideoFrame | HTMLVideoElement });
        const output = context.getCurrentTexture();
        if (horizontal && vertical && (width !== target.width || height !== target.height)) {
          if (!mid || mid.width !== target.width || mid.height !== height) {
            mid?.destroy();
            mid = texture(target.width, height);
          }
          horizontal(encoder, src, mid);
          vertical(encoder, mid, output);
        } else copy(encoder, src, output);
        device.queue.submit([encoder.finish()]);
        if (++submissions % 8 === 0) {
          if (pendingSince === undefined) {
            pendingSince = performance.now();
            void device.queue.onSubmittedWorkDone().then(
              () => {
                pendingSince = undefined;
              },
              () => lost('queue failed')
            );
          } else if (performance.now() - pendingSince > 250) {
            throw Error('GPU queue stalled');
          }
        }
      }
    };
  } catch (error) {
    dispose();
    throw error;
  }
}
