import { useEffect, useRef, useState } from 'react';
import { Alert } from 'antd';
import clsx from 'clsx';
import { useAtomValue, useSetAtom } from 'jotai';
import { useTranslation } from 'react-i18next';

import { encoderCodecQuery } from '@/lib/encoder.ts';
import {
  publishRecordingSource,
  type RecordingEnd,
  type RecordingPacket
} from '@/lib/recording-source.ts';
import { captureMediaElement } from '@/lib/screenshot.ts';
import { getBaseUrl } from '@/lib/service.ts';
import { client } from '@/lib/websocket.ts';
import { mouseStyleAtom } from '@/jotai/mouse';
import { screenshotSourceAtom, videoDelayShownAtom, viewerDelayAtom } from '@/jotai/screen.ts';

import type { ViewerDelay } from './delay-meter.ts';
import DirectWorker from './direct.worker.ts?worker&inline';
import type { MuxedPicture } from './h265-mp4.ts';
import { MsePlayback } from './mse-playback.ts';
import { useHiddenStop } from './use-hidden-stop.ts';
import { usePresentation } from './use-presentation';
import { ScreenViewport } from './viewport.tsx';

type WorkerEvent = {
  type?: string;
  timestamp?: number;
  picture?: MuxedPicture;
  packet?: RecordingPacket;
  delay?: ViewerDelay;
  code?: string;
  detail?: string;
};

// Direct H.265 for a browser whose WebCodecs does not decode it but whose
// <video> does: Firefox, and Chrome on some systems. The worker keeps the
// connection as for WebCodecs and wraps the pictures into MP4 fragments; the
// video element plays them through Media Source Extensions.
export const H265Mse = ({
  sampleEntry,
  onEncoderConflict
}: {
  sampleEntry: 'hvc1' | 'hev1';
  onEncoderConflict: (reconfigured?: boolean) => boolean;
}) => {
  const { t } = useTranslation();
  const mouseStyle = useAtomValue(mouseStyleAtom);
  const setScreenshotSource = useSetAtom(screenshotSourceAtom);
  const delayShown = useAtomValue(videoDelayShownAtom);
  const setViewerDelay = useSetAtom(viewerDelayAtom);
  const [error, setError] = useState<string | null>(null);
  const videoRef = useRef<HTMLVideoElement>(null);
  const workerRef = useRef<Worker | null>(null);
  const { layer } = usePresentation(videoRef, 'video');
  const paused = useHiddenStop();
  const pausedRef = useRef(paused);
  useEffect(() => {
    pausedRef.current = paused;
    workerRef.current?.postMessage({ type: 'pause', paused });
  }, [paused]);

  useEffect(() => {
    const video = videoRef.current;
    if (!video) return;
    setError(null);
    const worker = new DirectWorker();
    workerRef.current = worker;
    const playback = new MsePlayback(video, {
      buffered: (timestamp) => worker.postMessage({ type: 'mse-buffered', timestamp }),
      restart: () => worker.postMessage({ type: 'mse-restart' }),
      requestKeyframe: () => worker.postMessage({ type: 'mse-keyframe' }),
      failed: () => {
        closePlayer('stream-error');
        setError('screen.encoderUnsupported');
      }
    });
    let recorder: {
      onPacket: (packet: RecordingPacket) => void;
      onEnd: (reason: RecordingEnd) => void;
    } | null = null;
    const endRecording = (reason: RecordingEnd) => {
      const active = recorder;
      recorder = null;
      worker.postMessage({ type: 'record', record: false });
      active?.onEnd(reason);
    };

    worker.onmessage = (event: MessageEvent<WorkerEvent>) => {
      const { type, timestamp, picture, packet, delay, code, detail } = event.data;
      if (type === 'mse-start') playback.start();
      else if (type === 'mse-picture' && picture && timestamp !== undefined)
        playback.add(picture, timestamp);
      else if (type === 'record-packet' && packet) recorder?.onPacket(packet);
      else if (type === 'delay' && delay) setViewerDelay({ ...delay, ...playback.measure() });
      else if (type === 'stream-error') {
        endRecording('stream-error');
        if (code === 'encoder-conflict' && onEncoderConflict(detail === 'encoder-reconfigured'))
          return;
        if (detail) console.error('Direct video stream rejected:', detail);
        setError(
          code === 'unsupported-codec' ? 'screen.encoderUnsupported' : 'screen.encoderConflict'
        );
      }
    };
    if (pausedRef.current) worker.postMessage({ type: 'pause', paused: true });
    worker.postMessage({
      type: 'mse',
      sampleEntry,
      url: `${getBaseUrl('ws')}/api/stream/video/direct?${encoderCodecQuery('h265')}`
    });
    publishRecordingSource({
      codec: 'h265',
      start: (onPacket, onEnd) => {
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

    function closePlayer(reason: RecordingEnd) {
      if (workerRef.current !== worker) return;
      endRecording(reason);
      publishRecordingSource(null);
      worker.onmessage = null;
      worker.postMessage({ type: 'stop' });
      worker.terminate();
      workerRef.current = null;
      playback.dispose();
      setScreenshotSource(null);
      setViewerDelay(null);
    }

    return () => closePlayer('closed');
  }, [onEncoderConflict, sampleEntry, setScreenshotSource, setViewerDelay]);

  useEffect(() => {
    workerRef.current?.postMessage({ type: 'delay', shown: delayShown });
    return () => setViewerDelay(null);
  }, [delayShown, setViewerDelay]);

  // As in h264-direct.tsx: /api/ws learns of a power cut before this socket does.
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

  const updateScreenshotSource = () => {
    const element = videoRef.current;
    if (!element || element.readyState < HTMLMediaElement.HAVE_CURRENT_DATA) return;
    const { videoWidth: width, videoHeight: height } = element;
    if (!width || !height) return;
    setScreenshotSource({ width, height, capture: () => captureMediaElement(element) });
  };

  return (
    <div className="relative h-full min-h-0 w-full min-w-0 overflow-hidden">
      <ScreenViewport layer={layer}>
        <video
          id="screen"
          ref={videoRef}
          className={clsx('block touch-none select-none', mouseStyle)}
          muted
          autoPlay
          playsInline
          disablePictureInPicture
          controls={false}
          onClick={(e) => {
            e.stopPropagation();
            e.preventDefault();
          }}
          onLoadedData={updateScreenshotSource}
          onResize={updateScreenshotSource}
        />
      </ScreenViewport>
      {error && (
        <Alert
          className="absolute top-6 left-1/2 z-50 max-w-[min(90%,560px)] -translate-x-1/2"
          type="error"
          showIcon
          message={t('screen.encoderError')}
          description={t(error)}
        />
      )}
    </div>
  );
};
