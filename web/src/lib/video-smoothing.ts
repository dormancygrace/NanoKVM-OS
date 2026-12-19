import { getVideoSmoothing } from './localstorage.ts';

export type VideoSmoothing = 'webgl' | 'canvas' | 'off';
export type SmoothingSupport = { webgl: boolean; canvas: boolean };

const SOFTWARE_WEBGL_RENDERER =
  /swiftshader|llvmpipe|softpipe|software rasterizer|microsoft basic render driver/i;

export function isSoftwareWebGLRenderer(renderer: string): boolean {
  return SOFTWARE_WEBGL_RENDERER.test(renderer);
}

export function isSoftwareWebGLContext(gl: WebGL2RenderingContext): boolean {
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

// Default to WebGL when supported, then Canvas 2D, then the raw unsmoothed path.
export function resolveVideoSmoothing(
  stored: VideoSmoothing | null | undefined,
  support: SmoothingSupport
): VideoSmoothing {
  if (stored === 'off') return 'off';
  if (stored === 'canvas') return support.canvas ? 'canvas' : 'off';
  return support.webgl ? 'webgl' : support.canvas ? 'canvas' : 'off';
}

export function nextSmoothingFallback(
  failed: 'webgl' | 'canvas',
  support: SmoothingSupport
): VideoSmoothing {
  if (failed === 'webgl') return support.canvas ? 'canvas' : 'off';
  return 'off';
}

let cachedSupport: SmoothingSupport | null = null;

// Probe once per page (rejecting software WebGL) and release the test context right away.
export function getSmoothingSupport(): SmoothingSupport {
  if (cachedSupport) return cachedSupport;
  if (typeof document === 'undefined') {
    cachedSupport = { webgl: false, canvas: false };
    return cachedSupport;
  }

  let webgl = false;
  try {
    const testCanvas = document.createElement('canvas');
    const gl = testCanvas.getContext('webgl2', {
      alpha: false,
      antialias: false,
      failIfMajorPerformanceCaveat: true
    });
    if (gl) {
      webgl = !isSoftwareWebGLContext(gl);
      gl.getExtension('WEBGL_lose_context')?.loseContext();
    }
  } catch {
    // WebGL2 unavailable.
  }

  let canvas = false;
  try {
    const testCanvas = document.createElement('canvas');
    canvas = testCanvas.getContext('2d', { alpha: false }) !== null;
  } catch {
    // Canvas 2D unavailable.
  }

  cachedSupport = { webgl, canvas };
  return cachedSupport;
}

export function markSmoothingUnavailable(failed: 'webgl' | 'canvas'): SmoothingSupport {
  const current = getSmoothingSupport();
  cachedSupport =
    failed === 'webgl' ? { ...current, webgl: false } : { webgl: false, canvas: false };
  return cachedSupport;
}

export function getEffectiveVideoSmoothing(): VideoSmoothing {
  return resolveVideoSmoothing(getVideoSmoothing(), getSmoothingSupport());
}
