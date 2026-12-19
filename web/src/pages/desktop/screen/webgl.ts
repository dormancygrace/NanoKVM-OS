import type { Transport } from './render-policy';
import type { Renderer, Surface } from './renderer';

const SOFTWARE_WEBGL_RENDERER =
  /swiftshader|llvmpipe|softpipe|software rasterizer|microsoft basic render driver/i;

function isSoftwareWebGLRenderer(renderer: string): boolean {
  return SOFTWARE_WEBGL_RENDERER.test(renderer);
}

function isSoftwareWebGLContext(gl: WebGL2RenderingContext): boolean {
  try {
    const ext = gl.getExtension('WEBGL_debug_renderer_info');
    const renderer = ext
      ? String(gl.getParameter(ext.UNMASKED_RENDERER_WEBGL) ?? '')
      : String(gl.getParameter(gl.RENDERER) ?? '');
    return isSoftwareWebGLRenderer(renderer);
  } catch {
    return false;
  }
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
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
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

export function createGl(
  canvas: Surface,
  high: boolean,
  transport: Transport,
  fail: (error: unknown) => void
): Renderer {
  const gl = canvas.getContext('webgl2', {
    // Keep the underlying WebRTC video composited as in the WebGPU path.
    alpha: transport === 'video',
    depth: false,
    antialias: false,
    failIfMajorPerformanceCaveat: true
  }) as WebGL2RenderingContext | null;
  if (!gl) throw Error('hardware WebGL2 unavailable');
  let state: GlState;
  try {
    if (isSoftwareWebGLContext(gl)) throw Error('software WebGL2');
    state = initWebGL(gl);
  } catch (error) {
    gl.getExtension('WEBGL_lose_context')?.loseContext();
    throw error;
  }
  const limit = gl.getParameter(gl.MAX_TEXTURE_SIZE);
  const lost = () => fail('context lost');
  canvas.addEventListener('webglcontextlost', lost);
  const { videoTex, program, midTex, fbo } = state;
  let uploads = 0;
  return {
    draw(source, { width, height }, target, damage) {
      if (gl.isContextLost()) throw Error('context lost');
      if (Math.max(width, height) > limit) throw Error('texture limit');
      gl.activeTexture(gl.TEXTURE0);
      gl.bindTexture(gl.TEXTURE_2D, videoTex);
      const allocate = state.texWidth !== width || state.texHeight !== height;
      if (allocate) {
        gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, gl.RGBA, gl.UNSIGNED_BYTE, source);
        state.texWidth = width;
        state.texHeight = height;
      } else if (damage && 'y' in damage) {
        gl.pixelStorei(gl.UNPACK_SKIP_ROWS, damage.y);
        try {
          gl.texSubImage2D(
            gl.TEXTURE_2D,
            0,
            0,
            damage.y,
            width,
            damage.height,
            gl.RGBA,
            gl.UNSIGNED_BYTE,
            source
          );
        } finally {
          gl.pixelStorei(gl.UNPACK_SKIP_ROWS, 0);
        }
      } else if (damage) {
        for (const { tile, bitmap } of damage)
          gl.texSubImage2D(gl.TEXTURE_2D, 0, tile.x, tile.y, gl.RGBA, gl.UNSIGNED_BYTE, bitmap);
      } else gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, gl.RGBA, gl.UNSIGNED_BYTE, source);
      if ((allocate || ++uploads % 120 === 0) && gl.getError() !== gl.NO_ERROR)
        throw Error('source upload failed');
      gl.useProgram(state.program);
      gl.uniform1i(state.uTex, 0);
      gl.activeTexture(gl.TEXTURE0);

      // 1:1 copy when not downscaling.
      if (!high || (target.width === width && target.height === height)) {
        gl.bindFramebuffer(gl.FRAMEBUFFER, null);
        gl.viewport(0, 0, target.width, target.height);
        gl.bindTexture(gl.TEXTURE_2D, state.videoTex);
        gl.uniform1i(state.uPass, 2);
        gl.drawArrays(gl.TRIANGLES, 0, 3);
        return;
      }

      if (state.midWidth !== target.width || state.midHeight !== height) {
        state.midWidth = target.width;
        state.midHeight = height;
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
        gl.framebufferTexture2D(
          gl.FRAMEBUFFER,
          gl.COLOR_ATTACHMENT0,
          gl.TEXTURE_2D,
          state.midTex,
          0
        );
        if (
          gl.checkFramebufferStatus(gl.FRAMEBUFFER) !== gl.FRAMEBUFFER_COMPLETE ||
          gl.getError() !== gl.NO_ERROR
        )
          throw Error('incomplete framebuffer');
      }

      // Pass 0: horizontal (srcWidth x srcHeight -> dstWidth x srcHeight).
      gl.bindFramebuffer(gl.FRAMEBUFFER, state.fbo);
      gl.viewport(0, 0, target.width, height);
      gl.bindTexture(gl.TEXTURE_2D, state.videoTex);
      gl.uniform2f(state.uSrcSize, width, height);
      gl.uniform2f(state.uDstSize, target.width, height);
      gl.uniform2f(state.uDir, 1.0, 0.0);
      gl.uniform1i(state.uPass, 0);
      gl.drawArrays(gl.TRIANGLES, 0, 3);

      // Pass 1: vertical (dstWidth x srcHeight -> dstWidth x dstHeight).
      gl.bindFramebuffer(gl.FRAMEBUFFER, null);
      gl.viewport(0, 0, target.width, target.height);
      gl.bindTexture(gl.TEXTURE_2D, state.midTex);
      gl.uniform2f(state.uSrcSize, target.width, height);
      gl.uniform2f(state.uDstSize, target.width, target.height);
      gl.uniform2f(state.uDir, 0.0, 1.0);
      gl.uniform1i(state.uPass, 1);
      gl.drawArrays(gl.TRIANGLES, 0, 3);
      return;
    },
    dispose() {
      canvas.removeEventListener('webglcontextlost', lost);
      gl.deleteTexture(videoTex);
      gl.deleteTexture(midTex);
      gl.deleteFramebuffer(fbo);
      gl.deleteProgram(program);
      gl.getExtension('WEBGL_lose_context')?.loseContext();
    }
  };
}
