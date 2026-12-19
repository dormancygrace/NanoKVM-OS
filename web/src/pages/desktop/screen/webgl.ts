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

