import { useCallback, useEffect, useRef, useState } from 'react';
import clsx from 'clsx';
import { useAtomValue, useSetAtom } from 'jotai';

import { stopFrameDetect } from '@/api/stream.ts';
import { getVideoCapabilities } from '@/api/vm.ts';
import { captureMediaElement } from '@/lib/screenshot.ts';
import { getBaseUrl } from '@/lib/service.ts';
import { markSmoothingUnavailable, nextSmoothingFallback } from '@/lib/video-smoothing.ts';
import { mouseStyleAtom } from '@/jotai/mouse.ts';
import {
  resolutionAtom,
  screenRecordingAtom,
  screenshotSourceAtom,
  smoothingSupportAtom,
  videoScaleAtom,
  videoSmoothingAtom
} from '@/jotai/screen.ts';

import { FrameDownscaler, measureDisplaySize, observeDisplaySize } from './downscaler.ts';
import { publishScreenMediaElement } from './geometry.ts';
import { mjpegTilesSupported } from './mjpeg-mode.ts';
import { startTileStream } from './mjpeg-tiles.ts';
import { ScreenViewport } from './viewport.tsx';

const INITIAL_RETRY_DELAY = 1000;
const MAX_RETRY_DELAY = 10000;
const STREAM_HEALTH_INTERVAL = 1000;
const HIDDEN_STOP_DELAY = 5000;

// Whether the stream should stop: the tab has been hidden for 5 s and nothing
// records it. The device then stops reading and encoding JPEGs for nobody;
// the stream opens again as soon as the tab is shown.
function useHiddenStop() {
  const recording = useAtomValue(screenRecordingAtom);
  const [stopped, setStopped] = useState(false);
  useEffect(() => {
    let timer: number | undefined;
    const update = () => {
      window.clearTimeout(timer);
      timer = undefined;
      if (recording || document.visibilityState === 'visible') setStopped(false);
      else timer = window.setTimeout(() => setStopped(true), HIDDEN_STOP_DELAY);
    };
    update();
    document.addEventListener('visibilitychange', update);
    return () => {
      window.clearTimeout(timer);
      document.removeEventListener('visibilitychange', update);
    };
  }, [recording]);
  return stopped;
}

// Tiles over a WebSocket: only the parts of the picture that changed, where
// the server says it sends them; otherwise the classic stream of whole JPEGs.
export const Mjpeg = () => {
  const [tiles, setTiles] = useState<boolean | null>(mjpegTilesSupported);
  useEffect(() => {
    if (tiles !== null) return;
    let active = true;
    getVideoCapabilities()
      .then((rsp) => active && setTiles(rsp.code === 0 && rsp.data?.stream?.mjpeg?.tiles === true))
      .catch(() => active && setTiles(false));
    return () => {
      active = false;
    };
  }, [tiles]);
  if (tiles === null) return null;
  return tiles ? <MjpegTiles /> : <MjpegImage />;
};

const MjpegTiles = () => {
  const resolution = useAtomValue(resolutionAtom);
  const mouseStyle = useAtomValue(mouseStyleAtom);
  const videoScale = useAtomValue(videoScaleAtom);
  const smoothing = useAtomValue(videoSmoothingAtom);
  const setSmoothingSupport = useSetAtom(smoothingSupportAtom);
  const setVideoSmoothing = useSetAtom(videoSmoothingAtom);
  const setScreenshotSource = useSetAtom(screenshotSourceAtom);
  const canvasRef = useRef<HTMLCanvasElement>(null);
  const redrawRef = useRef<(() => void) | null>(null);
  const stopped = useHiddenStop();

  useEffect(() => {
    redrawRef.current?.();
  }, [videoScale]);

  useEffect(() => {
    const canvas = canvasRef.current;
    if (!canvas) return;
    if (stopped) {
      // The socket is closed and nothing retries; the next connection starts
      // with a whole picture.
      setScreenshotSource(null);
      return;
    }

    const handleFallback = (failedMode: 'webgl' | 'canvas') => {
      const nextSupport = markSmoothingUnavailable(failedMode);
      setSmoothingSupport(nextSupport);
      setVideoSmoothing(nextSmoothingFallback(failedMode, nextSupport));
    };
    let displaySize = { width: 0, height: 0 };
    let source: HTMLCanvasElement = canvas;
    let downscaler: FrameDownscaler | null = null;
    const redraw = () => {
      if (!downscaler || !source.width || !source.height) return;
      downscaler.draw(source, source.width, source.height, displaySize.width, displaySize.height);
    };

    if (smoothing !== 'off') {
      downscaler = new FrameDownscaler(canvas, smoothing, {
        onContextRestored: redraw,
        onFailure: handleFallback
      });
      if (!downscaler.ready) {
        downscaler.dispose();
        handleFallback(smoothing);
        return;
      }
      source = document.createElement('canvas');
      displaySize = measureDisplaySize(canvas);
    }

    const smooth = downscaler !== null;
    const context = source.getContext('2d', { alpha: false });
    if (!context) {
      downscaler?.dispose();
      if (smoothing !== 'off') handleFallback(smoothing);
      return;
    }

    if (smooth) publishScreenMediaElement(source);

    const stopResize = smooth
      ? observeDisplaySize(canvas, (size) => {
          displaySize = size;
          redraw();
        })
      : null;
    redrawRef.current = smooth
      ? () => {
          displaySize = measureDisplaySize(canvas);
          redraw();
        }
      : null;

    void stopFrameDetect(10).catch(() => {});
    setScreenshotSource(null);

    const publish = (width: number, height: number) => {
      source.width = width;
      source.height = height;
      canvas.dataset.mediaWidth = String(width);
      canvas.dataset.mediaHeight = String(height);
      setScreenshotSource({
        width,
        height,
        capture: () =>
          new Promise<Blob>((resolve, reject) =>
            source.toBlob(
              (blob) => (blob ? resolve(blob) : reject(new Error('screenshot-encode-failed'))),
              'image/png'
            )
          )
      });
    };

    const stopStream = startTileStream<ImageBitmap>({
      connect: () => new WebSocket(`${getBaseUrl('ws')}/api/stream/mjpeg/tiles`),
      decode: (tile) => createImageBitmap(new Blob([tile.jpeg], { type: 'image/jpeg' })),
      draw: (message, decoded, first) => {
        // The first picture of this effect publishes the screenshot source
        // again, also when the canvas keeps its size.
        if (first || source.width !== message.width || source.height !== message.height) {
          publish(message.width, message.height);
        }
        for (const { tile, bitmap } of decoded) {
          context.drawImage(bitmap, tile.x, tile.y, tile.width, tile.height);
        }
        if (downscaler) {
          downscaler.drawTiles(
            source,
            source.width,
            source.height,
            decoded.map(({ tile, bitmap }) => ({
              x: tile.x,
              y: tile.y,
              width: tile.width,
              height: tile.height,
              bitmap
            })),
            displaySize.width,
            displaySize.height
          );
        }
      },
      later: (callback, ms) => {
        const timer = window.setTimeout(callback, ms);
        return () => window.clearTimeout(timer);
      }
    });

    return () => {
      redrawRef.current = null;
      if (smooth) publishScreenMediaElement(null);
      stopResize?.();
      stopStream();
      downscaler?.dispose();
    };
  }, [resolution, setScreenshotSource, setSmoothingSupport, setVideoSmoothing, smoothing, stopped]);

  useEffect(() => () => setScreenshotSource(null), [setScreenshotSource]);

  return (
    <ScreenViewport>
      <canvas
        ref={canvasRef}
        id="screen"
        className={clsx('block touch-none select-none', mouseStyle)}
      ></canvas>
    </ScreenViewport>
  );
};

const MjpegImage = () => {
  const resolution = useAtomValue(resolutionAtom);
  const mouseStyle = useAtomValue(mouseStyleAtom);
  const setScreenshotSource = useSetAtom(screenshotSourceAtom);
  const [hasError, setHasError] = useState(false);
  const [streamNonce, setStreamNonce] = useState(0);
  const image = useRef<HTMLImageElement>(null);
  const retryDelay = useRef(INITIAL_RETRY_DELAY);
  const retryTimer = useRef<number | undefined>(undefined);
  const stopped = useHiddenStop();
  const streamURL = `${getBaseUrl('http')}/api/stream/mjpeg`;
  const streamSrc = hasError || stopped ? undefined : `${streamURL}?v=${streamNonce}`;

  const reconnect = useCallback(() => {
    if (retryTimer.current !== undefined) {
      return;
    }

    setHasError(true);

    retryTimer.current = window.setTimeout(() => {
      retryTimer.current = undefined;
      setStreamNonce((current) => current + 1);
      setHasError(false);
    }, retryDelay.current);
    retryDelay.current = Math.min(retryDelay.current * 2, MAX_RETRY_DELAY);
  }, []);

  const resetRetryDelay = useCallback(() => {
    retryDelay.current = INITIAL_RETRY_DELAY;
  }, []);

  const markFrameReady = useCallback(() => {
    resetRetryDelay();
    const element = image.current;
    if (!element?.naturalWidth || !element.naturalHeight) return;
    setScreenshotSource({
      width: element.naturalWidth,
      height: element.naturalHeight,
      capture: () => captureMediaElement(element)
    });
  }, [resetRetryDelay, setScreenshotSource]);

  useEffect(() => () => setScreenshotSource(null), [setScreenshotSource]);

  useEffect(() => {
    // Pause frame detect for a while so the first frames arrive. The server
    // ignores this when frame detect is off, so it needs no local state.
    void stopFrameDetect(10).catch(() => {});
    window.clearTimeout(retryTimer.current);
    retryTimer.current = undefined;
    retryDelay.current = INITIAL_RETRY_DELAY;
    setScreenshotSource(null);
    setHasError(false);
    setStreamNonce((current) => current + 1);

    return () => window.clearTimeout(retryTimer.current);
  }, [resolution, setScreenshotSource]);

  useEffect(() => {
    if (!stopped) return;
    // Without a source the request ends, and nothing retries meanwhile.
    window.clearTimeout(retryTimer.current);
    retryTimer.current = undefined;
    retryDelay.current = INITIAL_RETRY_DELAY;
    setHasError(false);
    setScreenshotSource(null);
    // A new URL for when the tab is shown again, so the browser opens a new
    // request rather than taking the old picture from its cache.
    setStreamNonce((current) => current + 1);
  }, [stopped, setScreenshotSource]);

  useEffect(() => {
    if (stopped) return;
    const healthTimer = window.setInterval(() => {
      if (image.current?.complete && image.current.naturalWidth === 0 && !hasError) {
        reconnect();
      }
    }, STREAM_HEALTH_INTERVAL);

    return () => window.clearInterval(healthTimer);
  }, [hasError, reconnect, stopped]);

  return (
    <ScreenViewport>
      <img
        ref={image}
        id="screen"
        className={clsx('block touch-none select-none', mouseStyle)}
        style={{
          visibility: hasError || stopped ? 'hidden' : 'visible'
        }}
        src={streamSrc}
        onLoad={markFrameReady}
        onError={() => {
          if (stopped) return;
          setScreenshotSource(null);
          reconnect();
        }}
        alt="screen"
      />
    </ScreenViewport>
  );
};
