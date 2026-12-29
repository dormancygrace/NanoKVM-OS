import { useEffect, useRef, useState } from 'react';
import { Alert } from 'antd';
import clsx from 'clsx';
import { useAtomValue, useSetAtom } from 'jotai';
import { useTranslation } from 'react-i18next';

import { encoderCodecQuery, getEncoderCodec, isEncoderCodecSupported } from '@/lib/encoder.ts';
import { getDirectPlayback } from '@/lib/localstorage';
import {
  publishRecordingSource,
  type RecordingEnd,
  type RecordingPacket
} from '@/lib/recording-source.ts';
import { getBaseUrl } from '@/lib/service.ts';
import { client } from '@/lib/websocket.ts';
import { mouseStyleAtom } from '@/jotai/mouse';
import {
  screenshotSourceAtom,
  settledViewScaleAtom,
  videoDelayShownAtom,
  videoScaleAtom,
  viewerDelayAtom
} from '@/jotai/screen.ts';

// Inline: a tab left open across a device reboot would fetch the worker script
// over its stale connection, and the player would wait until that fetch failed.
import type { ViewerDelay } from './delay-meter.ts';
import DirectWorker from './direct.worker.ts?worker&inline';
import { measureDisplaySize, observeDisplaySize } from './display-size';
import { rendererSettingsAtom, rendererStatusAtom } from './presentation-state';
import type { Status } from './renderer';
import { useHiddenStop } from './use-hidden-stop.ts';
import { ScreenViewport } from './viewport.tsx';

export const H264Direct = ({
  onEncoderConflict
}: {
  onEncoderConflict: (reconfigured?: boolean) => boolean;
}) => {
  const { t } = useTranslation();
  const mouseStyle = useAtomValue(mouseStyleAtom);
  const setScreenshotSource = useSetAtom(screenshotSourceAtom);
  const [fatalError, setFatalError] = useState<string | null>(null);

  const canvasRef = useRef<HTMLCanvasElement>(null);
  const workerRef = useRef<Worker | null>(null);
  const settings = useAtomValue(rendererSettingsAtom);
  const setStatus = useSetAtom(rendererStatusAtom);
  const initial = useRef(settings);
  const scale = useAtomValue(videoScaleAtom);
  const viewScale = useAtomValue(settledViewScaleAtom);
  const delayShown = useAtomValue(videoDelayShownAtom);
  const delayShownRef = useRef(delayShown);
  const setViewerDelay = useSetAtom(viewerDelayAtom);
  useEffect(() => {
    delayShownRef.current = delayShown;
    workerRef.current?.postMessage({ type: 'delay', shown: delayShown });
    return () => setViewerDelay(null);
  }, [delayShown, setViewerDelay]);
  const paused = useHiddenStop();
  const pausedRef = useRef(paused);
  useEffect(() => {
    pausedRef.current = paused;
    workerRef.current?.postMessage({ type: 'pause', paused });
  }, [paused]);
  useEffect(() => {
    initial.current = settings;
    workerRef.current?.postMessage({ type: 'renderer', settings });
  }, [settings]);
  useEffect(() => {
    const canvas = canvasRef.current;
    if (canvas)
      return observeDisplaySize(canvas, (display) =>
        workerRef.current?.postMessage({ type: 'resize', display })
      );
  }, [scale, viewScale]);
  const screenshotRequests = useRef(
    new Map<
      number,
      {
        resolve: (blob: Blob) => void;
        reject: (error: Error) => void;
        timer: ReturnType<typeof setTimeout>;
      }
    >()
  );
  const nextScreenshotRequest = useRef(1);
  const translationRef = useRef(t);

  useEffect(() => {
    translationRef.current = t;
  }, [t]);

  // /api/ws sends heartbeats, so after a power cut it learns of the loss and comes
  // back well before the silent Direct socket does; the worker then checks its socket.
  useEffect(() => {
    let previous = client.getConnectionStatus();
    let lost = false;
    return client.subscribeConnectionStatus(() => {
      const status = client.getConnectionStatus();
      if (previous === 'connected' && status !== 'connected') lost = true;
      if (status === 'connected' && lost) {
        workerRef.current?.postMessage({ type: 'check' });
        lost = false;
      }
      previous = status;
    });
  }, []);

  useEffect(() => {
    let disposed = false;
    const pendingScreenshots = screenshotRequests.current;
    // The recording that receives this worker's frames, if any.
    let recorder: {
      onPacket: (packet: RecordingPacket) => void;
      onEnd: (reason: RecordingEnd) => void;
    } | null = null;
    const endRecording = (reason: RecordingEnd) => {
      const active = recorder;
      recorder = null;
      workerRef.current?.postMessage({ type: 'record', record: false });
      active?.onEnd(reason);
    };
    const requestedCodec = getEncoderCodec();
    setFatalError(null);

    void isEncoderCodecSupported('direct', requestedCodec).then((supported) => {
      if (disposed) return;
      if (!window.VideoDecoder) {
        setFatalError(translationRef.current('screen.encoderUnsupported'));
        return;
      }
      if (!canvasRef.current) return;

      const codec = supported ? requestedCodec : 'h264';

      const worker = new DirectWorker();
      workerRef.current = worker;
      const offscreen = canvasRef.current.transferControlToOffscreen();
      const query = encoderCodecQuery(codec);
      const url = `${getBaseUrl('ws')}/api/stream/video/direct?${query}`;
      const diagnosticParams = new URLSearchParams(window.location.search);
      const diagnostics = diagnosticParams.get('directStats') === '1';
      const requestedDecoder = diagnosticParams.get('directDecoder');
      const decoderPreference =
        diagnostics && requestedDecoder === 'software'
          ? 'prefer-software'
          : diagnostics && requestedDecoder === 'default'
            ? 'no-preference'
            : diagnostics && requestedDecoder === 'hardware'
              ? 'prefer-hardware'
              : undefined;
      const requestedRender = diagnosticParams.get('directRender');
      const renderMode =
        requestedRender === 'immediate' || requestedRender === 'vsync'
          ? requestedRender
          : getDirectPlayback();
      const playoutDelayMs = diagnosticParams.has('directBufferMs')
        ? Number(diagnosticParams.get('directBufferMs'))
        : undefined;
      const flowControl = !diagnostics || diagnosticParams.get('directFlow') !== 'off';
      worker.onmessage = (
        event: MessageEvent<{
          type?: string;
          status?: Status;
          width?: number;
          height?: number;
          code?: string;
          detail?: string;
          requestId?: number;
          blob?: Blob;
          packet?: RecordingPacket;
          delay?: ViewerDelay;
          stats?: {
            seconds: number;
            counts: Record<string, number>;
            renderer: string;
            renderMode: string;
            decoderPreference?: string;
          };
        }>
      ) => {
        const { type, width, height, code, detail } = event.data;
        if (type === 'renderer' && event.data.status) {
          if (!disposed) setStatus(event.data.status);
          return;
        }
        if (type === 'delay' && event.data.delay) {
          if (!disposed && delayShownRef.current) setViewerDelay(event.data.delay);
          return;
        }
        if (type === 'record-packet' && event.data.packet) {
          recorder?.onPacket(event.data.packet);
          return;
        }
        if (type === 'screenshot-result' && event.data.requestId) {
          const pending = pendingScreenshots.get(event.data.requestId);
          if (!pending) return;
          pendingScreenshots.delete(event.data.requestId);
          clearTimeout(pending.timer);
          if (event.data.blob) pending.resolve(event.data.blob);
          else
            pending.reject(
              new Error(code === 'no-frame' ? 'screenshot-no-video' : 'screenshot-encode-failed')
            );
          return;
        }
        if (type === 'direct-stats' && diagnostics && event.data.stats && canvasRef.current) {
          canvasRef.current.dataset.directStats = JSON.stringify(event.data.stats);
          const output = document.getElementById('direct-diagnostics');
          if (output)
            output.textContent = `Direct ${event.data.stats.renderer} ${event.data.stats.renderMode} (${event.data.stats.decoderPreference ?? 'prefer-hardware'}): received ${event.data.stats.counts.received ?? 0}, decoded ${event.data.stats.counts.decoded ?? 0}, submitted ${event.data.stats.counts.painted ?? 0} / ${event.data.stats.seconds.toFixed(2)}s`;
          return;
        }
        if (type === 'stream-error') {
          endRecording('stream-error');
          if (code === 'encoder-conflict' && onEncoderConflict(detail === 'encoder-reconfigured'))
            return;
          if (detail) console.error('Direct video stream rejected:', detail);
          setFatalError(
            translationRef.current(
              code === 'unsupported-codec' ? 'screen.encoderUnsupported' : 'screen.encoderConflict'
            )
          );
          return;
        }
        if (type !== 'frame-size' || !width || !height || !canvasRef.current) return;

        canvasRef.current.dataset.mediaWidth = String(width);
        canvasRef.current.dataset.mediaHeight = String(height);
        setScreenshotSource({
          width,
          height,
          capture: () =>
            new Promise<Blob>((resolve, reject) => {
              const activeWorker = workerRef.current;
              if (!activeWorker) {
                reject(new Error('screenshot-no-video'));
                return;
              }
              const requestId = nextScreenshotRequest.current++;
              const timer = setTimeout(() => {
                pendingScreenshots.delete(requestId);
                reject(new Error('screenshot-encode-failed'));
              }, 5000);
              pendingScreenshots.set(requestId, { resolve, reject, timer });
              activeWorker.postMessage({ type: 'screenshot', requestId });
            })
        });
      };
      if (pausedRef.current) worker.postMessage({ type: 'pause', paused: true });
      worker.postMessage(
        {
          type: 'video',
          codec,
          canvas: offscreen,
          settings: initial.current,
          display: measureDisplaySize(canvasRef.current),
          url,
          diagnostics,
          decoderPreference,
          renderMode,
          playoutDelayMs,
          flowControl
        },
        [offscreen]
      );
      if (delayShownRef.current) worker.postMessage({ type: 'delay', shown: true });
      publishRecordingSource({
        codec,
        start: (onPacket, onEnd) => {
          if (disposed) {
            onEnd('closed');
            return () => {};
          }
          if (recorder) endRecording('stopped');
          const active = { onPacket, onEnd };
          recorder = active;
          worker.postMessage({ type: 'record', record: true });
          return () => {
            if (recorder === active) endRecording('stopped');
          };
        },
        requestKeyframe: () => worker.postMessage({ type: 'keyframe' })
      });
    });

    return () => {
      disposed = true;
      setStatus(null);
      endRecording('closed');
      publishRecordingSource(null);
      const worker = workerRef.current;
      workerRef.current = null;
      if (worker) {
        worker.postMessage({ type: 'stop' });
        worker.terminate();
      }
      setScreenshotSource(null);
      pendingScreenshots.forEach(({ reject, timer }) => {
        clearTimeout(timer);
        reject(new Error('screenshot-no-video'));
      });
      pendingScreenshots.clear();
    };
  }, [onEncoderConflict, setScreenshotSource, setStatus, setViewerDelay]);

  return (
    <div className="relative h-full min-h-0 w-full min-w-0 overflow-hidden">
      <ScreenViewport>
        <canvas
          id="screen"
          ref={canvasRef}
          className={clsx('block touch-none select-none', mouseStyle)}
        ></canvas>
      </ScreenViewport>
      {new URLSearchParams(window.location.search).get('directStats') === '1' && (
        <output
          id="direct-diagnostics"
          className="pointer-events-none absolute bottom-1 left-1 bg-black/70 px-2 text-xs text-white"
        />
      )}
      {fatalError && (
        <Alert
          className="absolute top-6 left-1/2 z-50 max-w-[min(90%,560px)] -translate-x-1/2"
          type="error"
          showIcon
          message={t('screen.encoderError')}
          description={fatalError}
        />
      )}
    </div>
  );
};
