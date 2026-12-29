import { useCallback, useEffect, useRef, useState, type RefObject } from 'react';
import { useAuth } from '@/contexts/auth';
import { useAtom, useAtomValue, useSetAtom } from 'jotai';

import { resolveInputAdapter } from '@/lib/input-adapter.ts';
import { effectiveMouseModeAtom, inputAdapterAtom } from '@/jotai/mouse.ts';
import {
  inputRegionAtom,
  inputRegionSelectingAtom,
  resolutionAtom,
  screenTextOpenAtom,
  settledViewScaleAtom,
  twoFingersMoveViewAtom,
  videoScaleAtom,
  viewAtom
} from '@/jotai/screen.ts';

import { getMediaSize, getRenderedMediaRect, type MediaSize } from './geometry.ts';
import { createPointerTracker, findChanges, toLuma } from './pointer-finder.ts';
import { onPointerMove } from './pointer-moves.ts';
import { createTwoFingers, viewGestureEvent } from './two-fingers.ts';
import {
  clampView,
  followView,
  nearestPoint,
  settleView,
  wholeView,
  zoomView,
  type Point,
  type View
} from './view-zoom.ts';

// How the pointer is looked for in the picture (pointer-finder.ts).
const LOOK_EVERY_MS = 100;
const LOOK_AFTER_MOVE_MS = 700;
const LOOK_WIDTH = 960;

// What two fingers that go the same way do over an enlarged picture.
export function useTwoFingerDrag() {
  const role = useAuth().account.role;
  const mode = useAtomValue(effectiveMouseModeAtom);
  const adapter = useAtomValue(inputAdapterAtom);
  const moveView = useAtomValue(twoFingersMoveViewAtom);
  const scrolls = role !== 'viewer' && !!mode && resolveInputAdapter(adapter, mode) === 'touchpad';
  // With the relative mouse the picture follows the pointer by itself.
  const choice = scrolls && mode === 'absolute';
  return { choice, movesView: choice ? moveView : !scrolls };
}

// The whole frame and the part of it that is shown, in the frame's pixels.
function getPicture(container: HTMLElement, videoScale: number, resolution: MediaSize | null) {
  const screen = container.querySelector('#screen');
  const viewport = screen?.parentElement;
  const media = screen && getMediaSize(screen, resolution);
  if (!screen || !viewport || !media) return null;
  const width = viewport.offsetWidth;
  const height = viewport.offsetHeight;
  if (!width || !height) return null;
  if (viewport.dataset.cropped === 'true') {
    // Laid out larger than the viewport, which cuts the region out of it.
    const element = screen as HTMLElement;
    const scaleX = element.offsetWidth / media.width;
    const scaleY = element.offsetHeight / media.height;
    return {
      screen,
      media,
      size: { width: width * videoScale, height: height * videoScale },
      region: {
        left: -element.offsetLeft / scaleX,
        top: -element.offsetTop / scaleY,
        width: width / scaleX,
        height: height / scaleY
      }
    };
  }
  const shown = getRenderedMediaRect(new DOMRect(0, 0, width, height), media);
  return {
    screen,
    media,
    size: { width: shown.width * videoScale, height: shown.height * videoScale },
    region: { left: 0, top: 0, width: media.width, height: media.height }
  };
}

// Enlarges the picture with two fingers and, in relative mode, keeps the
// computer's pointer in sight.
export function useViewZoom(containerRef: RefObject<HTMLDivElement | null>) {
  const [view, setView] = useAtom(viewAtom);
  const setSettledScale = useSetAtom(settledViewScaleAtom);
  const videoScale = useAtomValue(videoScaleAtom);
  const resolution = useAtomValue(resolutionAtom);
  const inputRegion = useAtomValue(inputRegionAtom);
  const selecting = useAtomValue(inputRegionSelectingAtom);
  const readingText = useAtomValue(screenTextOpenAtom);
  const mode = useAtomValue(effectiveMouseModeAtom);
  const { movesView } = useTwoFingerDrag();
  // Kept while the listeners below change in the middle of a gesture.
  const [fingers] = useState(createTwoFingers);

  // The view as last set: several touches can arrive before the next render.
  const viewRef = useRef(view);
  useEffect(() => {
    viewRef.current = view;
  }, [view]);
  const show = useCallback(
    (next: View) => {
      viewRef.current = next;
      setView(next);
    },
    [setView]
  );

  useEffect(() => {
    const timer = setTimeout(() => setSettledScale(view.scale), 200);
    return () => clearTimeout(timer);
  }, [view.scale, setSettledScale]);

  // Another picture, and the tools that measure the whole one.
  const tool = selecting || readingText;
  const source = JSON.stringify([inputRegion, resolution]);
  useEffect(() => {
    show(wholeView);
    return () => show(wholeView);
  }, [source, tool, show]);

  // The console turned, or made room for the agent.
  useEffect(() => {
    const container = containerRef.current;
    if (!container) return;
    const observer = new ResizeObserver(() => {
      if (viewRef.current.scale === 1) return;
      const picture = getPicture(container, videoScale, resolution);
      if (picture) show(clampView(viewRef.current, box(container), picture.size));
    });
    observer.observe(container);
    return () => observer.disconnect();
  }, [containerRef, resolution, show, videoScale]);

  // Ahead of the mouse (mouse/absolute.tsx, relative.tsx): a movement used here must not turn the wheel as well. The
  // mouse still sees every finger come and go.
  useEffect(() => {
    const container = containerRef.current;
    if (!container || tool) return;
    // An ancestor's capture comes first in every browser, also for a touch on
    // the container itself. The buttons over the picture are in it too, and a
    // finger may rest on the keyboard: only those on the console count.
    const area = container.parentElement ?? container;
    const inside = (event: TouchEvent) =>
      Array.from(event.touches).filter((touch) => container.contains(touch.target as Node));
    const options = { capture: true, passive: false };
    const point = ({ x, y }: Point) => {
      const bounds = container.getBoundingClientRect();
      return { x: x - bounds.left - bounds.width / 2, y: y - bounds.top - bounds.height / 2 };
    };
    let claimed = false;
    const start = (event: TouchEvent) => {
      claimed = false;
      const touches = inside(event);
      fingers.start(touches);
      // No mouse listens for a viewer: the browser must not enlarge the page.
      if (touches.length > 1 && event.cancelable) event.preventDefault();
    };
    const move = (event: TouchEvent) => {
      const step = fingers.move(inside(event));
      if (!step) return;
      if (step.kind === 'drag' && !(movesView && viewRef.current.scale > 1)) return;
      if (event.cancelable) event.preventDefault();
      event.stopImmediatePropagation();
      if (step.kind === 'wait') return;
      // The mouse sees no movement here. Cancel its pending right click even
      // if both fingers return to their starting positions before lifting.
      if (!claimed) {
        claimed = true;
        container.dispatchEvent(new Event(viewGestureEvent));
      }
      const picture = getPicture(container, videoScale, resolution);
      if (!picture) return;
      const from = point(step.from);
      const to = point(step.to);
      const anchor = nearestPoint(viewRef.current, from, picture.size);
      const next = zoomView(
        viewRef.current,
        anchor,
        { x: anchor.x + to.x - from.x, y: anchor.y + to.y - from.y },
        step.ratio
      );
      show(clampView(next, box(container), picture.size));
    };
    const end = (event: TouchEvent) => {
      const touches = inside(event);
      fingers.start(touches);
      const settled = settleView(viewRef.current);
      if (touches.length < 2 && settled !== viewRef.current) show(settled);
    };
    area.addEventListener('touchstart', start, options);
    area.addEventListener('touchmove', move, options);
    area.addEventListener('touchend', end, options);
    area.addEventListener('touchcancel', end, options);
    return () => {
      area.removeEventListener('touchstart', start, options);
      area.removeEventListener('touchmove', move, options);
      area.removeEventListener('touchend', end, options);
      area.removeEventListener('touchcancel', end, options);
    };
  }, [containerRef, fingers, movesView, resolution, show, tool, videoScale]);

  const follows = mode === 'relative' && view.scale > 1;
  useEffect(() => {
    const container = containerRef.current;
    if (!container || !follows) return;
    return followPointer(
      container,
      () => getPicture(container, videoScale, resolution),
      () => viewRef.current,
      show
    );
  }, [containerRef, follows, resolution, show, videoScale]);
}

const box = (container: HTMLElement) => ({
  width: container.clientWidth,
  height: container.clientHeight
});

function followPointer(
  container: HTMLElement,
  getCurrentPicture: () => ReturnType<typeof getPicture>,
  getView: () => View,
  show: (view: View) => void
) {
  let tracker: ReturnType<typeof createPointerTracker> | null = null;
  let previous: { luma: Uint8Array; at: number } | null = null;
  let lastMove = 0;
  let timer: ReturnType<typeof setTimeout> | undefined;
  let frame = 0;
  const canvas = document.createElement('canvas');
  const context = canvas.getContext('2d', { alpha: false, willReadFrequently: true });

  const look = () => {
    const picture = getCurrentPicture();
    if (!picture || !context || !tracker) return;
    const shrink = Math.min(1, LOOK_WIDTH / picture.media.width);
    const width = Math.max(1, Math.round(picture.media.width * shrink));
    const height = Math.max(1, Math.round(picture.media.height * shrink));
    if (canvas.width !== width || canvas.height !== height) {
      canvas.width = width;
      canvas.height = height;
      previous = null;
    }
    const now = performance.now();
    try {
      context.drawImage(picture.screen as CanvasImageSource, 0, 0, width, height);
      const luma = toLuma(context.getImageData(0, 0, width, height).data);
      if (previous) {
        const changes = findChanges(previous.luma, luma, { width, height }).map((spot) => ({
          x: spot.x / shrink,
          y: spot.y / shrink,
          width: spot.width / shrink,
          height: spot.height / shrink
        }));
        tracker.changed(changes, previous.at, now);
      }
      previous = { luma, at: now };
    } catch {
      // No frame to read now: the sent movement is still added up.
      previous = null;
    }
  };

  const tick = () => {
    look();
    glide();
    if (performance.now() - lastMove < LOOK_AFTER_MOVE_MS) {
      timer = setTimeout(tick, LOOK_EVERY_MS);
    } else {
      timer = undefined;
      previous = null;
    }
  };

  // Goes after the pointer smoothly: a find can move it by a jump.
  const glide = () => {
    if (!frame) frame = requestAnimationFrame(step);
  };
  const step = () => {
    frame = 0;
    const picture = getCurrentPicture();
    if (!picture || !tracker) return;
    const { region, size } = picture;
    const { x, y } = tracker.position;
    const view = getView();
    const target = followView(
      view,
      {
        x: ((x - region.left) / region.width - 0.5) * size.width,
        y: ((y - region.top) / region.height - 0.5) * size.height
      },
      box(container),
      size
    );
    const dx = target.x - view.x;
    const dy = target.y - view.y;
    if (Math.hypot(dx, dy) < 1) return;
    show({ scale: view.scale, x: view.x + dx * 0.25, y: view.y + dy * 0.25 });
    glide();
  };

  const unsubscribe = onPointerMove((deltaX, deltaY) => {
    lastMove = performance.now();
    if (!tracker) {
      const picture = getCurrentPicture();
      if (!picture) return;
      const { region, size, media } = picture;
      const view = getView();
      // Until it is found, the pointer is taken to be in the middle.
      tracker = createPointerTracker(media, {
        x: region.left + (0.5 - view.x / view.scale / size.width) * region.width,
        y: region.top + (0.5 - view.y / view.scale / size.height) * region.height
      });
    }
    if (timer === undefined) tick();
    tracker.moved(deltaX, deltaY, lastMove);
    glide();
  });

  return () => {
    unsubscribe();
    clearTimeout(timer);
    cancelAnimationFrame(frame);
  };
}
