import { isSoftwareWebGLContext, type VideoSmoothing } from '@/lib/video-smoothing.ts';

export type TargetSize = { width: number; height: number };

export type DamagedTile = {
  x: number;
  y: number;
  width: number;
  height: number;
  bitmap: ImageBitmap;
};

export type DownscalerOptions = {
  desynchronized?: boolean;
  allowSoftwareWebGL?: boolean;
  contextLossTimeoutMs?: number;
  onContextRestored?: () => void;
  onFailure?: (failed: 'webgl' | 'canvas') => void;
};

const DEFAULT_CONTEXT_LOSS_TIMEOUT_MS = 3000;

// Target backing size in physical pixels: never upscale beyond the source frame.
export function computeDownscaleSize(
  srcWidth: number,
  srcHeight: number,
  displayWidth: number,
  displayHeight: number
): TargetSize {
  if (srcWidth <= 0 || srcHeight <= 0) return { width: 1, height: 1 };
  if (displayWidth <= 0 || displayHeight <= 0) return { width: srcWidth, height: srcHeight };
  const scale = Math.min(1, displayWidth / srcWidth, displayHeight / srcHeight);
  return {
    width: Math.max(1, Math.round(srcWidth * scale)),
    height: Math.max(1, Math.round(srcHeight * scale))
  };
}

export function measureDisplaySize(element: Element): TargetSize {
  const rect = element.getBoundingClientRect();
  const dpr = window.devicePixelRatio || 1;
  return {
    width: Math.max(0, Math.round(rect.width * dpr)),
    height: Math.max(0, Math.round(rect.height * dpr))
  };
}

export function observeDisplaySize(
  element: Element,
  onResize: (size: TargetSize) => void
): () => void {
  let lastWidth = -1;
  let lastHeight = -1;
  const emit = () => {
    const size = measureDisplaySize(element);
    if (size.width === lastWidth && size.height === lastHeight) return;
    lastWidth = size.width;
    lastHeight = size.height;
    onResize(size);
  };
  emit();
  const observer = new ResizeObserver(emit);
  observer.observe(element);
  window.addEventListener('resize', emit);
  return () => {
    observer.disconnect();
    window.removeEventListener('resize', emit);
  };
}

const VERTEX_SHADER = `#version 300 es
const vec2 POS[3] = vec2[3](vec2(-1.0, -1.0), vec2(3.0, -1.0), vec2(-1.0, 3.0));
out vec2 v_uv;
void main() {
  vec2 p = POS[gl_VertexID];
  v_uv = p * 0.5 + 0.5;
  gl_Position = vec4(p, 0.0, 1.0);
}`;

// Lightweight 2-pass separable Mitchell-Netravali (B=1/3, C=1/3) in sRGB space
// (no linear-light conversion, RGBA8 intermediate buffer). Pass 2 copies 1:1.
const FRAGMENT_SHADER = `#version 300 es
precision highp float;
uniform sampler2D u_tex;
uniform vec2 u_srcSize;
uniform vec2 u_dstSize;
uniform vec2 u_dir;
uniform int u_pass;
in vec2 v_uv;
out vec4 outColor;

float mitchell(float x) {
  if (x >= 2.0) return 0.0;
  float x2 = x * x;
  float x3 = x2 * x;
  if (x < 1.0) return (7.0 * x3 - 12.0 * x2 + 5.3333333) / 6.0;
  return (-2.3333333 * x3 + 12.0 * x2 - 20.0 * x + 10.6666667) / 6.0;
}

void main() {
  if (u_pass == 2) {
    outColor = vec4(texture(u_tex, vec2(v_uv.x, 1.0 - v_uv.y)).rgb, 1.0);
    return;
  }

  vec2 uvBase = u_pass == 1 ? vec2(v_uv.x, 1.0 - v_uv.y) : v_uv;
  float srcLen = dot(u_srcSize, u_dir);
  float dstLen = dot(u_dstSize, u_dir);
  float scale = max(srcLen / dstLen, 1.0);
  float support = min(2.0 * scale, 32.0);
  float invScale = 1.0 / scale;

  float center = dot(uvBase * u_srcSize, u_dir) - 0.5;
  int iMin = int(floor(center - support));
  int iMax = int(ceil(center + support));

  vec3 sum = vec3(0.0);
  float wSum = 0.0;

  for (int i = iMin; i <= iMax; i++) {
    float w = mitchell(abs(float(i) - center) * invScale);
    if (w == 0.0) continue;
    float coord = (float(i) + 0.5) / srcLen;
    vec2 uv = mix(uvBase, vec2(coord), u_dir);
    sum += texture(u_tex, uv).rgb * w;
    wSum += w;
  }

  vec3 res = (wSum > 0.0) ? (sum / wSum) : vec3(0.0);
  outColor = vec4(clamp(res, 0.0, 1.0), 1.0);
}`;

type GlState = {
  gl: WebGL2RenderingContext;
  program: WebGLProgram;
  videoTex: WebGLTexture;
  midTex: WebGLTexture;
  fbo: WebGLFramebuffer;
  uTex: WebGLUniformLocation | null;
  uSrcSize: WebGLUniformLocation | null;
  uDstSize: WebGLUniformLocation | null;
  uDir: WebGLUniformLocation | null;
  uPass: WebGLUniformLocation | null;
  texWidth: number;
  texHeight: number;
  midWidth: number;
  midHeight: number;
};

type CanvasLike = HTMLCanvasElement | OffscreenCanvas;
type Context2D = CanvasRenderingContext2D | OffscreenCanvasRenderingContext2D;

function compileShader(gl: WebGL2RenderingContext, type: number, source: string): WebGLShader {
  const shader = gl.createShader(type);
  if (!shader) throw new Error('shader-create-failed');
  gl.shaderSource(shader, source);
  gl.compileShader(shader);
  if (!gl.getShaderParameter(shader, gl.COMPILE_STATUS)) {
    const info = gl.getShaderInfoLog(shader) ?? 'compile-failed';
    gl.deleteShader(shader);
    throw new Error(info);
  }
  return shader;
}

function makeTexture(gl: WebGL2RenderingContext): WebGLTexture {
  const tex = gl.createTexture();
  if (!tex) throw new Error('texture-create-failed');
  gl.bindTexture(gl.TEXTURE_2D, tex);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
  return tex;
}

function initWebGL(gl: WebGL2RenderingContext): GlState {
  const vs = compileShader(gl, gl.VERTEX_SHADER, VERTEX_SHADER);
  const fs = compileShader(gl, gl.FRAGMENT_SHADER, FRAGMENT_SHADER);
  const program = gl.createProgram();
  if (!program) {
    gl.deleteShader(vs);
    gl.deleteShader(fs);
    throw new Error('program-create-failed');
  }
  gl.attachShader(program, vs);
  gl.attachShader(program, fs);
  gl.linkProgram(program);
  gl.deleteShader(vs);
  gl.deleteShader(fs);
  if (!gl.getProgramParameter(program, gl.LINK_STATUS)) {
    const info = gl.getProgramInfoLog(program) ?? 'link-failed';
    gl.deleteProgram(program);
    throw new Error(info);
  }
  const fbo = gl.createFramebuffer();
  if (!fbo) {
    gl.deleteProgram(program);
    throw new Error('fbo-create-failed');
  }
  let videoTex: WebGLTexture | null = null;
  let midTex: WebGLTexture | null = null;
  try {
    videoTex = makeTexture(gl);
    midTex = makeTexture(gl);
  } catch (error) {
    if (videoTex) gl.deleteTexture(videoTex);
    if (midTex) gl.deleteTexture(midTex);
    gl.deleteFramebuffer(fbo);
    gl.deleteProgram(program);
    throw error;
  }
  return {
    gl,
    program,
    videoTex,
    midTex,
    fbo,
    uTex: gl.getUniformLocation(program, 'u_tex'),
    uSrcSize: gl.getUniformLocation(program, 'u_srcSize'),
    uDstSize: gl.getUniformLocation(program, 'u_dstSize'),
    uDir: gl.getUniformLocation(program, 'u_dir'),
    uPass: gl.getUniformLocation(program, 'u_pass'),
    texWidth: 0,
    texHeight: 0,
    midWidth: 0,
    midHeight: 0
  };
}

export class FrameDownscaler {
  readonly mode: VideoSmoothing;
  private readonly canvas: CanvasLike;
  private readonly options?: DownscalerOptions;
  private glState: GlState | null = null;
  private ctx2d: Context2D | null = null;
  private srcWidth = 0;
  private srcHeight = 0;
  private lastDisplayWidth = 0;
  private lastDisplayHeight = 0;
  private displayGeneration = 0;
  private capturing = false;
  private hasTextureFrame = false;
  private contextLost = false;
  private contextLossTimer: ReturnType<typeof setTimeout> | null = null;
  private failed = false;
  private readonly onContextLost: (event: Event) => void;
  private readonly onContextRestored: () => void;

  constructor(canvas: CanvasLike, requested: VideoSmoothing, options?: DownscalerOptions) {
    this.canvas = canvas;
    this.options = options;
    this.mode = requested;
    this.onContextLost = (event: Event) => {
      event.preventDefault();
      this.contextLost = true;
      this.hasTextureFrame = false;
      this.clearContextLossTimer();
      const timeoutMs = this.options?.contextLossTimeoutMs ?? DEFAULT_CONTEXT_LOSS_TIMEOUT_MS;
      this.contextLossTimer = setTimeout(() => {
        this.contextLossTimer = null;
        if (this.contextLost) this.reportFailure('webgl');
      }, timeoutMs);
    };
    this.onContextRestored = () => {
      this.clearContextLossTimer();
      if (!this.glState || this.failed) return;
      try {
        this.glState = initWebGL(this.glState.gl);
        this.contextLost = false;
        this.hasTextureFrame = false;
        this.options?.onContextRestored?.();
      } catch {
        this.contextLost = true;
        this.reportFailure('webgl');
      }
    };

    // Never attempt to acquire a 2D context on a canvas that already tried WebGL2:
    // HTML Canvas locks a surface to its first context type. Callers must remount
    // with a fresh canvas on fallback when `ready` is false.
    if (requested === 'webgl') {
      let gl: WebGL2RenderingContext | null = null;
      try {
        gl = canvas.getContext('webgl2', {
          alpha: false,
          antialias: false,
          depth: false,
          stencil: false,
          failIfMajorPerformanceCaveat: !options?.allowSoftwareWebGL,
          // Keep the last frame readable for border auto-detection and magnifier/recording fallback.
          preserveDrawingBuffer: true
        }) as WebGL2RenderingContext | null;
      } catch {
        // WebGL2 unavailable.
      }
      if (!gl || (!options?.allowSoftwareWebGL && isSoftwareWebGLContext(gl))) {
        gl?.getExtension('WEBGL_lose_context')?.loseContext();
        this.reportFailure('webgl');
        return;
      }
      try {
        this.glState = initWebGL(gl);
        canvas.addEventListener('webglcontextlost', this.onContextLost);
        canvas.addEventListener('webglcontextrestored', this.onContextRestored);
      } catch {
        gl.getExtension('WEBGL_lose_context')?.loseContext();
        this.reportFailure('webgl');
      }
      return;
    }

    let ctx: Context2D | null = null;
    try {
      ctx = canvas.getContext('2d', {
        alpha: false,
        desynchronized: options?.desynchronized
      }) as Context2D | null;
    } catch {
      // Canvas 2D unavailable.
    }
    if (ctx) {
      this.ctx2d = ctx;
      return;
    }
    if (requested === 'canvas') {
      this.reportFailure('canvas');
    }
  }

  get ready(): boolean {
    return !this.failed && (this.glState !== null || this.ctx2d !== null);
  }

  private clearContextLossTimer() {
    if (this.contextLossTimer !== null) {
      clearTimeout(this.contextLossTimer);
      this.contextLossTimer = null;
    }
  }

  private reportFailure(failedMode: 'webgl' | 'canvas') {
    if (this.failed) return;
    this.failed = true;
    this.clearContextLossTimer();
    this.hasTextureFrame = false;
    this.options?.onFailure?.(failedMode);
  }

  draw(
    source: CanvasImageSource,
    srcWidth: number,
    srcHeight: number,
    displayWidth: number,
    displayHeight: number
  ): boolean {
    if (!this.ready || srcWidth <= 0 || srcHeight <= 0) return false;
    this.srcWidth = srcWidth;
    this.srcHeight = srcHeight;
    this.lastDisplayWidth = displayWidth;
    this.lastDisplayHeight = displayHeight;
    this.displayGeneration++;
    if (this.capturing) return false;

    if (this.glState) {
      if (this.contextLost || this.glState.gl.isContextLost()) return false;
      try {
        const state = this.glState;
        const { gl, videoTex } = state;
        gl.activeTexture(gl.TEXTURE0);
        gl.bindTexture(gl.TEXTURE_2D, videoTex);
        if (this.hasTextureFrame && state.texWidth === srcWidth && state.texHeight === srcHeight) {
          gl.texSubImage2D(
            gl.TEXTURE_2D,
            0,
            0,
            0,
            gl.RGBA,
            gl.UNSIGNED_BYTE,
            source as TexImageSource
          );
        } else {
          gl.texImage2D(
            gl.TEXTURE_2D,
            0,
            gl.RGBA,
            gl.RGBA,
            gl.UNSIGNED_BYTE,
            source as TexImageSource
          );
          state.texWidth = srcWidth;
          state.texHeight = srcHeight;
        }
        this.hasTextureFrame = true;
        return this.renderGl(displayWidth, displayHeight);
      } catch {
        this.reportFailure('webgl');
        return false;
      }
    }

    if (this.ctx2d) {
      try {
        const target =
          this.mode === 'off'
            ? { width: srcWidth, height: srcHeight }
            : computeDownscaleSize(srcWidth, srcHeight, displayWidth, displayHeight);
        if (this.canvas.width !== target.width || this.canvas.height !== target.height) {
          this.canvas.width = target.width;
          this.canvas.height = target.height;
        }
        if (this.mode === 'canvas') {
          this.ctx2d.imageSmoothingEnabled = true;
          this.ctx2d.imageSmoothingQuality = 'high';
        }
        this.ctx2d.drawImage(source, 0, 0, target.width, target.height);
        return true;
      } catch {
        if (this.mode === 'canvas') this.reportFailure('canvas');
        return false;
      }
    }

    return false;
  }

  // Upload only changed tiles into the retained WebGL texture when the frame size
  // matches; falls back to uploading `fullSource` on first frame, resize or restore.
  drawTiles(
    fullSource: CanvasImageSource,
    srcWidth: number,
    srcHeight: number,
    tiles: readonly DamagedTile[],
    displayWidth: number,
    displayHeight: number
  ): boolean {
    if (!this.glState) {
      return this.draw(fullSource, srcWidth, srcHeight, displayWidth, displayHeight);
    }
    if (!this.ready || srcWidth <= 0 || srcHeight <= 0) return false;
    if (this.contextLost || this.glState.gl.isContextLost()) return false;
    this.srcWidth = srcWidth;
    this.srcHeight = srcHeight;
    this.lastDisplayWidth = displayWidth;
    this.lastDisplayHeight = displayHeight;
    this.displayGeneration++;
    if (this.capturing) return false;

    const state = this.glState;
    if (!this.hasTextureFrame || state.texWidth !== srcWidth || state.texHeight !== srcHeight) {
      return this.draw(fullSource, srcWidth, srcHeight, displayWidth, displayHeight);
    }

    try {
      const { gl, videoTex } = state;
      gl.activeTexture(gl.TEXTURE0);
      gl.bindTexture(gl.TEXTURE_2D, videoTex);
      for (const tile of tiles) {
        gl.texSubImage2D(
          gl.TEXTURE_2D,
          0,
          tile.x,
          tile.y,
          gl.RGBA,
          gl.UNSIGNED_BYTE,
          tile.bitmap as TexImageSource
        );
      }
      return this.renderGl(displayWidth, displayHeight);
    } catch {
      this.reportFailure('webgl');
      return false;
    }
  }

  // Re-render the last uploaded WebGL texture at a new display size without a new frame.
  redraw(displayWidth: number, displayHeight: number): boolean {
    this.lastDisplayWidth = displayWidth;
    this.lastDisplayHeight = displayHeight;
    this.displayGeneration++;
    if (this.capturing) return true;
    if (!this.ready || !this.glState || !this.hasTextureFrame || this.contextLost) return false;
    try {
      return this.renderGl(displayWidth, displayHeight);
    } catch {
      this.reportFailure('webgl');
      return false;
    }
  }

  // Capture a full-resolution PNG from the retained WebGL source texture and
  // restore the latest requested display size (even if resized mid-capture).
  async captureSourceBlob(displayWidth?: number, displayHeight?: number): Promise<Blob> {
    if (!this.ready || !this.glState || !this.hasTextureFrame || this.contextLost) {
      throw new Error('screenshot-no-video');
    }
    const offscreen = this.canvas as OffscreenCanvas;
    if (typeof offscreen.convertToBlob !== 'function') {
      throw new Error('screenshot-encode-failed');
    }
    if (displayWidth !== undefined && displayHeight !== undefined && !this.capturing) {
      this.lastDisplayWidth = displayWidth;
      this.lastDisplayHeight = displayHeight;
    }
    const startGen = this.displayGeneration;
    const resized = this.canvas.width !== this.srcWidth || this.canvas.height !== this.srcHeight;
    this.capturing = true;
    try {
      if (resized) this.renderGl(this.srcWidth, this.srcHeight);
      return await offscreen.convertToBlob({ type: 'image/png' });
    } finally {
      this.capturing = false;
      if (
        (resized || this.displayGeneration !== startGen) &&
        this.ready &&
        this.glState &&
        this.hasTextureFrame &&
        !this.contextLost
      ) {
        this.renderGl(this.lastDisplayWidth, this.lastDisplayHeight);
      }
    }
  }

  private renderGl(displayWidth: number, displayHeight: number): boolean {
    const state = this.glState;
    if (!state || this.srcWidth <= 0 || this.srcHeight <= 0) return false;
    const { gl } = state;
    if (gl.isContextLost()) return false;
    const target = computeDownscaleSize(this.srcWidth, this.srcHeight, displayWidth, displayHeight);
    if (this.canvas.width !== target.width || this.canvas.height !== target.height) {
      this.canvas.width = target.width;
      this.canvas.height = target.height;
    }

    gl.useProgram(state.program);
    gl.uniform1i(state.uTex, 0);
    gl.activeTexture(gl.TEXTURE0);

    // 1:1 copy when not downscaling.
    if (target.width === this.srcWidth && target.height === this.srcHeight) {
      gl.bindFramebuffer(gl.FRAMEBUFFER, null);
      gl.viewport(0, 0, target.width, target.height);
      gl.bindTexture(gl.TEXTURE_2D, state.videoTex);
      gl.uniform1i(state.uPass, 2);
      gl.drawArrays(gl.TRIANGLES, 0, 3);
      return true;
    }

    if (state.midWidth !== target.width || state.midHeight !== this.srcHeight) {
      state.midWidth = target.width;
      state.midHeight = this.srcHeight;
      gl.bindTexture(gl.TEXTURE_2D, state.midTex);
      gl.texImage2D(
        gl.TEXTURE_2D,
        0,
        gl.RGBA8,
        state.midWidth,
        state.midHeight,
        0,
        gl.RGBA,
        gl.UNSIGNED_BYTE,
        null
      );
      gl.bindFramebuffer(gl.FRAMEBUFFER, state.fbo);
      gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, state.midTex, 0);
    }

    // Pass 0: horizontal (srcWidth x srcHeight -> dstWidth x srcHeight).
    gl.bindFramebuffer(gl.FRAMEBUFFER, state.fbo);
    gl.viewport(0, 0, target.width, this.srcHeight);
    gl.bindTexture(gl.TEXTURE_2D, state.videoTex);
    gl.uniform2f(state.uSrcSize, this.srcWidth, this.srcHeight);
    gl.uniform2f(state.uDstSize, target.width, this.srcHeight);
    gl.uniform2f(state.uDir, 1.0, 0.0);
    gl.uniform1i(state.uPass, 0);
    gl.drawArrays(gl.TRIANGLES, 0, 3);

    // Pass 1: vertical (dstWidth x srcHeight -> dstWidth x dstHeight).
    gl.bindFramebuffer(gl.FRAMEBUFFER, null);
    gl.viewport(0, 0, target.width, target.height);
    gl.bindTexture(gl.TEXTURE_2D, state.midTex);
    gl.uniform2f(state.uSrcSize, target.width, this.srcHeight);
    gl.uniform2f(state.uDstSize, target.width, target.height);
    gl.uniform2f(state.uDir, 0.0, 1.0);
    gl.uniform1i(state.uPass, 1);
    gl.drawArrays(gl.TRIANGLES, 0, 3);
    return true;
  }

  dispose() {
    this.clearContextLossTimer();
    this.hasTextureFrame = false;
    if (this.glState) {
      const { gl, program, videoTex, midTex, fbo } = this.glState;
      this.canvas.removeEventListener('webglcontextlost', this.onContextLost);
      this.canvas.removeEventListener('webglcontextrestored', this.onContextRestored);
      if (!gl.isContextLost()) {
        gl.deleteTexture(videoTex);
        gl.deleteTexture(midTex);
        gl.deleteFramebuffer(fbo);
        gl.deleteProgram(program);
      }
      this.glState = null;
    }
    this.ctx2d = null;
  }
}
