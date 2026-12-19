// One instance per terminal cell. A zero glyph leaves the row transparent
// for xterm's DOM renderer. All other cells include their own background.
declare const GPUBufferUsage: { UNIFORM: number; VERTEX: number; COPY_DST: number };
declare const GPUTextureUsage: {
  COPY_DST: number;
  TEXTURE_BINDING: number;
  RENDER_ATTACHMENT: number;
};

const shader = `
@group(0) @binding(0) var atlas: texture_2d<f32>;
@group(0) @binding(1) var<uniform> grid: vec2u;
struct Vertex {
  @builtin(position) pos: vec4f,
  @location(0) uv: vec2f,
  @location(1) fg: vec3f,
  @location(2) bg: vec3f
}
fn rgb(packed: u32) -> vec3f {
  return vec3f(vec3u(packed >> 16u, packed >> 8u, packed) & vec3u(255u)) / 255.;
}
@vertex fn vs(@builtin(vertex_index) v:u32, @builtin(instance_index) i:u32,
              @location(0) cell:vec3u) -> Vertex {
  let corner=vec2f(f32(v & 1u),f32(v >> 1u));
  let xy=vec2f(vec2u(i % grid.x, i / grid.x));
  let pos=(xy + corner) / vec2f(grid) * vec2f(2.,-2.) + vec2f(-1.,1.);
  let tile=vec2f(vec2u(cell.x % 32u, cell.x / 32u));
  let uv=(tile+corner)*vec2f(textureDimensions(atlas))/vec2f(32.,16.);
  return Vertex(vec4f(pos,select(2.,0.,cell.x!=0u),1.),uv,rgb(cell.y),rgb(cell.z));
}
@fragment fn fs(in:Vertex) -> @location(0) vec4f {
  let coverage=textureLoad(atlas,vec2i(in.uv),0).a;
  return vec4f(mix(in.bg,in.fg,coverage),1.);
}`;

export async function makePipeline(device: GPUDevice, format: GPUTextureFormat) {
  const module = device.createShaderModule({ code: shader });
  return device.createRenderPipelineAsync({
    layout: 'auto',
    vertex: {
      module,
      entryPoint: 'vs',
      buffers: [
        {
          arrayStride: 12,
          stepMode: 'instance',
          attributes: [{ shaderLocation: 0, offset: 0, format: 'uint32x3' }]
        }
      ]
    },
    fragment: { module, entryPoint: 'fs', targets: [{ format }] },
    primitive: { topology: 'triangle-strip' }
  });
}

// Fixed atlas covers printable ASCII, Latin-1 and Cyrillic. Slot 0 is reserved.
export function glyph(code: number) {
  if (!code) return 32;
  if ((code >= 32 && code <= 126) || (code >= 160 && code <= 255)) return code;
  return code >= 0x400 && code <= 0x4ff ? code - 0x400 + 256 : 0;
}

export function makeGrid(
  device: GPUDevice,
  pipeline: GPURenderPipeline,
  cols: number,
  rows: number,
  width: number,
  height: number,
  font: string
) {
  const cw = Math.ceil(width / cols),
    ch = Math.ceil(height / rows);
  if (Math.max(cw * 32, ch * 16) > device.limits.maxTextureDimension2D)
    throw Error('Glyph atlas exceeds WebGPU limits');
  const sheet = document.createElement('canvas');
  sheet.width = cw * 32;
  sheet.height = ch * 16;
  const ctx = sheet.getContext('2d');
  if (!ctx) throw Error('No glyph rasterizer');
  ctx.font = font;
  ctx.textBaseline = 'middle';
  ctx.textAlign = 'center';
  for (let slot = 33; slot < 512; slot++) {
    if (slot > 126 && slot < 160) continue;
    const x = (slot % 32) * cw,
      y = Math.floor(slot / 32) * ch;
    ctx.save();
    ctx.beginPath();
    ctx.rect(x, y, cw, ch);
    ctx.clip();
    ctx.fillText(String.fromCharCode(slot < 256 ? slot : slot + 0x300), x + cw / 2, y + ch / 2, cw);
    ctx.restore();
  }
  const size = [sheet.width, sheet.height];
  const texture = device.createTexture({
    size,
    format: 'rgba8unorm',
    usage:
      GPUTextureUsage.TEXTURE_BINDING | GPUTextureUsage.COPY_DST | GPUTextureUsage.RENDER_ATTACHMENT
  });
  device.queue.copyExternalImageToTexture({ source: sheet }, { texture }, size);
  const cells = new Uint32Array(cols * rows * 3);
  const buffer = device.createBuffer({
    size: cells.byteLength,
    usage: GPUBufferUsage.VERTEX | GPUBufferUsage.COPY_DST
  });
  const dimensions = device.createBuffer({
    size: 8,
    usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST
  });
  device.queue.writeBuffer(dimensions, 0, new Uint32Array([cols, rows]));
  const group = device.createBindGroup({
    layout: pipeline.getBindGroupLayout(0),
    entries: [
      { binding: 0, resource: texture.createView() },
      { binding: 1, resource: { buffer: dimensions } }
    ]
  });
  return {
    cells,
    draw(context: GPUCanvasContext, start: number, end: number) {
      const offset = start * cols * 12;
      device.queue.writeBuffer(buffer, offset, cells.buffer, offset, (end - start + 1) * cols * 12);
      const encoder = device.createCommandEncoder();
      const pass = encoder.beginRenderPass({
        colorAttachments: [
          {
            view: context.getCurrentTexture().createView(),
            loadOp: 'clear',
            clearValue: [0, 0, 0, 0],
            storeOp: 'store'
          }
        ]
      });
      pass.setPipeline(pipeline);
      pass.setVertexBuffer(0, buffer);
      pass.setBindGroup(0, group);
      pass.draw(4, cols * rows);
      pass.end();
      device.queue.submit([encoder.finish()]);
    },
    dispose() {
      texture.destroy();
      buffer.destroy();
      dimensions.destroy();
    }
  };
}
