export type TargetSize = { width: number; height: number };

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

