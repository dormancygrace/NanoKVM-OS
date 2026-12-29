import { useEffect, useRef, type RefObject } from 'react';
import { useAtomValue, useSetAtom } from 'jotai';

import { settledViewScaleAtom, videoScaleAtom } from '@/jotai/screen';

import { measureDisplaySize, observeDisplaySize } from './display-size';
import { rendererSettingsAtom, rendererStatusAtom } from './presentation-state';
import { candidates, type Status } from './render-policy';
import type { Presentation, Tile } from './renderer';

// #screen stays mounted for input, capture and analysis. Only the optional
// presentation layer changes. Never restart the peer or tile socket for this.
export function usePresentation(
  ref: RefObject<HTMLVideoElement | HTMLCanvasElement | null>,
  kind: 'video' | 'tiles'
) {
  const output = useRef<Status & { submitted: number }>({ backend: 'native', submitted: 0 });
  const layer = useRef<HTMLDivElement>(null);
  const submit = useRef<(tiles?: readonly Tile[]) => void>(() => {});
  const settings = useAtomValue(rendererSettingsAtom);
  const report = useSetAtom(rendererStatusAtom);
  const scale = useAtomValue(videoScaleAtom);
  const viewScale = useAtomValue(settledViewScaleAtom);
  const resize = useRef(() => {});
  useEffect(() => {
    const source = ref.current;
    const host = layer.current;
    if (!source || !host) return;
    const video = source instanceof HTMLVideoElement ? source : null;
    const base = video ? 'native' : 'canvas';
    const publish = (status: Status) => {
      output.current = { ...status, submitted: 0 };
      report(status);
    };
    publish({ backend: base });
    const preferred = candidates(kind, settings)[0];
    if (preferred === 'native' || (preferred === 'canvas' && !video && !settings.high)) {
      return () => report(null);
    }
    let presentation: Presentation | undefined;
    let disposed = false;
    let display = measureDisplaySize(source);
    let animation = 0;
    let callback = 0;
    let previous = -1;
    const paint = (tiles?: readonly Tile[]) => {
      if (!presentation?.active || document.hidden) return;
      const size = video
        ? { width: video.videoWidth, height: video.videoHeight }
        : { width: source.width, height: source.height };
      if (!size.width || !size.height || (video && video.readyState < 2)) return;
      const surface = presentation.submit(source, size, display, tiles);
      if (surface) output.current.submitted++;
      if (surface instanceof HTMLCanvasElement && host.firstChild !== surface)
        host.replaceChildren(surface);
    };
    const clearFrame = () => {
      previous = -1;
      host.replaceChildren();
    };
    const stop = () => {
      if (callback) video?.cancelVideoFrameCallback?.(callback);
      cancelAnimationFrame(animation);
      clearFrame();
    };
    let generation = 0;
    const tick = () => {
      const id = generation;
      if (!video || !presentation?.active) return;
      const time = video.getVideoPlaybackQuality?.().totalVideoFrames ?? video.currentTime;
      if (typeof video.requestVideoFrameCallback === 'function' || time !== previous) {
        previous = time;
        paint();
      }
      if (id !== generation || !presentation?.active) return;
      if (video.requestVideoFrameCallback) callback = video.requestVideoFrameCallback(tick);
      else animation = requestAnimationFrame(tick);
    };
    // Loading the optional shaders must not delay playback or bind a context
    // after a newer option has already taken over.
    void import('./renderer')
      .then((module) => {
        if (disposed) return;
        presentation = new module.Presentation(
          kind,
          settings,
          () => {
            const canvas = document.createElement('canvas');
            canvas.style.cssText = 'width:100%;height:100%;object-fit:inherit;display:block';
            return canvas;
          },
          (surface, status) => {
            generation++;
            stop();
            publish(status);
            if (video && surface) {
              if (video.requestVideoFrameCallback) callback = video.requestVideoFrameCallback(tick);
              else animation = requestAnimationFrame(tick);
            }
          },
          () => paint()
        );
        presentation.start();
      })
      .catch((error) => {
        if (!disposed) {
          stop();
          presentation?.dispose();
          publish({ backend: base, reason: String(error) });
        }
      });
    submit.current = paint;
    resize.current = () => {
      display = measureDisplaySize(source);
      paint();
    };
    const unobserve = observeDisplaySize(source, (size) => {
      display = size;
      paint();
    });
    const visible = () => {
      if (!document.hidden) paint();
    };
    video?.addEventListener('emptied', clearFrame);
    document.addEventListener('visibilitychange', visible);
    return () => {
      disposed = true;
      submit.current = () => {};
      resize.current = () => {};
      generation++;
      unobserve();
      stop();
      presentation?.dispose();
      report(null);
      video?.removeEventListener('emptied', clearFrame);
      document.removeEventListener('visibilitychange', visible);
    };
  }, [ref, kind, settings, report]);
  useEffect(() => resize.current(), [scale, viewScale]);
  return { layer, submit, output };
}
