import { useCallback, useEffect, useRef, useState } from 'react';

import { usbCompositionChangedEvent } from '@/api/virtual-device.ts';
import { refreshLiveStatus, subscribeLiveStatus } from '@/lib/live-status.ts';
import { getBaseUrl } from '@/lib/service.ts';

import type { EncoderIn, EncoderOut, WebcamFormat } from './webcam-encoder.worker.ts';
import EncoderWorker from './webcam-encoder.worker.ts?worker&inline';

// The webcam for the computer: this browser's camera, sent as JPEG frames to
// the UVC function of the USB gadget (server-cpp/src/usb/webcam.hpp). The
// camera runs only while the computer streams, at the size and rate it chose.

const preferenceKey = 'nanokvm.usb-webcam';
const quality = 0.8;

export type WebcamState =
  { kind: 'off' } | { kind: 'connecting' } | { kind: 'idle' } | ({ kind: 'streaming' } & Stream);

// What the computer streams: format, size and frame rate.
type Stream = { format: WebcamFormat; width: number; height: number; fps: number };

export type WebcamError = 'insecure' | 'denied' | 'camera' | 'connection' | 'taken' | 'h264';

function readPreference(): { enabled: boolean; deviceId: string } {
  try {
    const value = JSON.parse(localStorage.getItem(preferenceKey) ?? '{}');
    return {
      enabled: value.enabled === true,
      deviceId: typeof value.deviceId === 'string' ? value.deviceId : ''
    };
  } catch {
    return { enabled: false, deviceId: '' };
  }
}

type Session = {
  socket: WebSocket;
  // Encodes the frames (webcam-encoder.worker.ts); the page only hands over pictures.
  encoder: Worker;
  requested?: Stream;
  stream?: MediaStream;
  reader?: ReadableStreamDefaultReader<VideoFrame>;
  video?: HTMLVideoElement;
  timer?: number;
  // Bumped by every on/off so a camera that opens late is closed again.
  generation: number;
};

// Chromium and Safari hand out the camera's frames as they come; elsewhere a
// hidden video element is sampled at the frame rate.
type TrackProcessor = new (init: { track: MediaStreamTrack }) => {
  readable: ReadableStream<VideoFrame>;
};
const trackProcessor = (globalThis as { MediaStreamTrackProcessor?: TrackProcessor })
  .MediaStreamTrackProcessor;

function post(s: Session, message: EncoderIn, transfer: Transferable[] = []) {
  s.encoder.postMessage(message, transfer);
}

// Only administrators may send a camera (the server refuses others).
export const useUsbWebcam = (admin: boolean) => {
  const [composed, setComposed] = useState(false);
  const available = admin && composed;
  const [preferred, setPreferred] = useState(() => readPreference().enabled);
  // Another browser took the camera: this tab stops sending until switched on
  // again, and the stored preference, shared by the tabs, stays as it is.
  const [taken, setTaken] = useState(false);
  const wanted = preferred && !taken;
  const setWanted = useCallback((on: boolean) => {
    setTaken(false);
    setPreferred(on);
  }, []);
  const [deviceId, setDeviceId] = useState(() => readPreference().deviceId);
  const [devices, setDevices] = useState<MediaDeviceInfo[]>([]);
  const [state, setState] = useState<WebcamState>({ kind: 'off' });
  const [error, setError] = useState<WebcamError | ''>('');
  const session = useRef<Session | undefined>(undefined);
  const deviceRef = useRef(deviceId);

  useEffect(() => {
    try {
      localStorage.setItem(preferenceKey, JSON.stringify({ enabled: preferred, deviceId }));
    } catch {
      /* Storage may be unavailable. */
    }
  }, [preferred, deviceId]);

  useEffect(() => {
    const refresh = () => void refreshLiveStatus({ force: true });
    const unsubscribe = subscribeLiveStatus((live) => {
      if (!live) return;
      setComposed(Boolean(live.usb?.webcam));
    });
    window.addEventListener(usbCompositionChangedEvent, refresh);
    return () => {
      unsubscribe();
      window.removeEventListener(usbCompositionChangedEvent, refresh);
    };
  }, []);

  const listDevices = useCallback(async () => {
    if (!navigator.mediaDevices?.enumerateDevices) return;
    const all = await navigator.mediaDevices.enumerateDevices();
    setDevices(all.filter((d) => d.kind === 'videoinput' && d.deviceId));
  }, []);

  useEffect(() => {
    void listDevices();
    navigator.mediaDevices?.addEventListener?.('devicechange', listDevices);
    return () => navigator.mediaDevices?.removeEventListener?.('devicechange', listDevices);
  }, [listDevices]);

  const stopCamera = useCallback((s: Session) => {
    s.generation++;
    window.clearInterval(s.timer);
    s.timer = undefined;
    void s.reader?.cancel().catch(() => {});
    s.reader = undefined;
    s.stream?.getTracks().forEach((track) => track.stop());
    s.stream = undefined;
    if (s.video) s.video.srcObject = null;
    s.video = undefined;
    post(s, { type: 'stop' });
  }, []);

  const startCamera = useCallback(
    async (s: Session, { format, width, height, fps }: Stream) => {
      stopCamera(s);
      const generation = s.generation;
      setError('');
      let stream: MediaStream;
      try {
        stream = await navigator.mediaDevices.getUserMedia({
          audio: false,
          video: {
            ...(deviceRef.current ? { deviceId: { exact: deviceRef.current } } : {}),
            width: { ideal: width },
            height: { ideal: height },
            frameRate: { ideal: fps }
          }
        });
      } catch (e) {
        if (generation !== s.generation) return;
        setError((e as DOMException)?.name === 'NotAllowedError' ? 'denied' : 'camera');
        return;
      }
      if (generation !== s.generation || session.current !== s) {
        stream.getTracks().forEach((track) => track.stop());
        return;
      }
      // Labels appear once the camera is allowed.
      void listDevices();
      s.stream = stream;
      setError('');
      const intervalMs = Math.max(1000 / fps, 10);
      post(s, { type: 'start', generation, format, width, height, intervalMs, quality });
      const track = stream.getVideoTracks()[0];
      if (trackProcessor && track) {
        try {
          const reader = new trackProcessor({ track }).readable.getReader();
          s.reader = reader;
          for (;;) {
            const next = await reader.read();
            if (next.done) break;
            if (generation !== s.generation) {
              next.value.close();
              return;
            }
            post(s, { type: 'picture', picture: next.value }, [next.value]);
          }
        } catch {
          // A reader can fail to open, or its camera can disappear while reading.
        }
        if (generation === s.generation) {
          stopCamera(s);
          setError('camera');
        }
        return;
      }
      const video = document.createElement('video');
      video.muted = true;
      video.playsInline = true;
      video.srcObject = stream;
      s.video = video;
      try {
        await video.play();
      } catch {
        /* A muted inline video plays without a gesture; frames are sampled either way. */
      }
      if (generation !== s.generation) return;
      s.timer = window.setInterval(() => {
        if (video.videoWidth === 0) return;
        void createImageBitmap(video).then(
          (picture) => {
            if (generation !== s.generation) picture.close();
            else post(s, { type: 'picture', picture }, [picture]);
          },
          () => {}
        );
      }, intervalMs);
    },
    [listDevices, stopCamera]
  );

  useEffect(() => {
    if (!available || !wanted) {
      setState({ kind: 'off' });
      // Switched off: an old message goes; taken over by another browser: it stays.
      if (!preferred) setError('');
      return;
    }
    if (!window.isSecureContext || !navigator.mediaDevices?.getUserMedia) {
      setError('insecure');
      setState({ kind: 'off' });
      return;
    }
    let active = true;
    let retry: number | undefined;
    const connect = () => {
      setState({ kind: 'connecting' });
      const socket = new WebSocket(getBaseUrl('ws') + '/api/vm/usb/webcam');
      socket.binaryType = 'arraybuffer';
      socket.onopen = () => setError('');
      const s: Session = { socket, encoder: new EncoderWorker(), generation: 0 };
      session.current = s;
      s.encoder.onmessage = ({ data }: MessageEvent<EncoderOut>) => {
        if (session.current !== s) return;
        if (data.generation !== s.generation) {
          // A discarded frame will never receive a credit from the server.
          if (data.type === 'frame') post(s, { type: 'ack' });
          return;
        }
        if (data.type === 'unsupported') {
          stopCamera(s);
          setError('h264');
        } else if (socket.readyState === WebSocket.OPEN) socket.send(data.data);
      };
      socket.onmessage = ({ data }: MessageEvent<string | ArrayBuffer>) => {
        if (typeof data !== 'string') return;
        const windowSize = /^window ([1-4])$/.exec(data);
        if (windowSize) {
          post(s, { type: 'window', frames: Number(windowSize[1]) });
          return;
        }
        if (data === 'ack') {
          post(s, { type: 'ack' });
          return;
        }
        if (data === 'key') {
          post(s, { type: 'key' });
          return;
        }
        if (data === 'off') {
          s.requested = undefined;
          stopCamera(s);
          setError('');
          setState({ kind: 'idle' });
          return;
        }
        const on = /^on (mjpeg|h264|yuyv) (\d+) (\d+) (\d+)$/.exec(data);
        if (!on) return;
        const stream: Stream = {
          format: on[1] as WebcamFormat,
          width: +on[2],
          height: +on[3],
          fps: Math.round(10_000_000 / Math.max(+on[4], 1))
        };
        s.requested = stream;
        setState({ kind: 'streaming', ...stream });
        void startCamera(s, stream);
      };
      socket.onclose = (event) => {
        stopCamera(s);
        s.encoder.terminate();
        if (session.current === s) session.current = undefined;
        if (!active) return;
        if (event.code === 4001) {
          // Another browser has the camera now.
          setError('taken');
          setTaken(true);
          return;
        }
        setError('connection');
        setState({ kind: 'connecting' });
        retry = window.setTimeout(connect, 4000);
      };
    };
    setError('');
    connect();
    return () => {
      active = false;
      window.clearTimeout(retry);
      const s = session.current;
      session.current = undefined;
      if (s) {
        stopCamera(s);
        s.encoder.terminate();
        s.socket.onmessage = null;
        s.socket.onclose = null;
        s.socket.close();
      }
    };
  }, [available, wanted, preferred, startCamera, stopCamera]);

  const selectDevice = (id: string) => {
    if (deviceRef.current === id) return;
    deviceRef.current = id;
    setDeviceId(id);
    const s = session.current;
    if (s?.requested) void startCamera(s, s.requested);
  };

  return {
    available,
    wanted,
    setWanted,
    deviceId,
    setDeviceId: selectDevice,
    devices,
    listDevices,
    state,
    error
  };
};
