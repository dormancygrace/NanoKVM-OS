import { getVideoSmoothing } from './localstorage.ts';

export type VideoSmoothing = 'webgl' | 'canvas' | 'off';
export type SmoothingSupport = { webgl: boolean; canvas: boolean };

// Default to WebGL when supported, then Canvas 2D, then the raw unsmoothed path.
export function resolveVideoSmoothing(
  stored: VideoSmoothing | null | undefined,
  support: SmoothingSupport
): VideoSmoothing {
  if (stored === 'off') return 'off';
  if (stored === 'canvas') return support.canvas ? 'canvas' : 'off';
  return support.webgl ? 'webgl' : support.canvas ? 'canvas' : 'off';
}

let cachedSupport: SmoothingSupport | null = null;

// Probe once per page and release the test WebGL2 context right away.
export function getSmoothingSupport(): SmoothingSupport {
  if (cachedSupport) return cachedSupport;
  if (typeof document === 'undefined') {
    cachedSupport = { webgl: false, canvas: false };
    return cachedSupport;
  }

  let webgl = false;
  try {
    const testCanvas = document.createElement('canvas');
    const gl = testCanvas.getContext('webgl2', { alpha: false, antialias: false });
    if (gl) {
      webgl = true;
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

export function getEffectiveVideoSmoothing(): VideoSmoothing {
  return resolveVideoSmoothing(getVideoSmoothing(), getSmoothingSupport());
}
