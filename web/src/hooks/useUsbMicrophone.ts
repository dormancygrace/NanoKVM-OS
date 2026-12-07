import { useCallback, useEffect, useRef, useState } from 'react';

import { usbCompositionChangedEvent } from '@/api/virtual-device.ts';
import { refreshLiveStatus, subscribeLiveStatus } from '@/lib/live-status.ts';
import { getBaseUrl } from '@/lib/service.ts';

// The webcam's microphone for the computer: this browser's microphone, sent as
// 48 kHz mono 16-bit samples to the UAC1 function of the USB gadget
// (server-cpp/src/usb/microphone.hpp). It goes with the webcam: one switch
// turns both on (useUsbWebcam). The microphone is open only while the computer
// records.

const preferenceKey = 'nanokvm.usb-microphone';
const rate = 48000;
// 10 ms per message; more than 200 ms waiting to be sent means a slow link:
// samples are dropped rather than delayed further.
const chunk = 480;
const maxBuffered = 2 * rate * 0.2;

export type MicrophoneState = 'off' | 'connecting' | 'idle' | 'streaming';
export type MicrophoneError = 'insecure' | 'denied' | 'microphone' | 'connection' | 'taken';

// Converts to 16-bit in the audio thread and hands over 10 ms at a time.
const worklet = `
registerProcessor('nanokvm-usb-microphone', class extends AudioWorkletProcessor {
  constructor() { super(); this.buffer = new Int16Array(${chunk}); this.length = 0; }
  process(inputs) {
    const samples = inputs[0] && inputs[0][0];
    if (samples) {
      for (let i = 0; i < samples.length; i++) {
        const v = Math.max(-1, Math.min(1, samples[i]));
        this.buffer[this.length++] = v < 0 ? v * 0x8000 : v * 0x7fff;
        if (this.length === ${chunk}) {
          this.port.postMessage(this.buffer.buffer, [this.buffer.buffer]);
          this.buffer = new Int16Array(${chunk});
          this.length = 0;
        }
      }
    }
    return true;
  }
});
`;

function readDevice(): string {
  try {
    const value = JSON.parse(localStorage.getItem(preferenceKey) ?? '{}');
    return typeof value.deviceId === 'string' ? value.deviceId : '';
  } catch {
    return '';
  }
}

type Session = {
  socket: WebSocket;
  requested: boolean;
  stream?: MediaStream;
  context?: AudioContext;
  // Bumped by every on/off so a microphone that opens late is closed again.
  generation: number;
};

// Only administrators may send a microphone (the server refuses others). On
// while the webcam's switch is on.
export const useUsbMicrophone = (admin: boolean, switchedOn: boolean) => {
  const [composed, setComposed] = useState(false);
  const available = admin && composed;
  // Another browser took the microphone: this tab stops sending until the
  // switch is turned on again.
  const [taken, setTaken] = useState(false);
  useEffect(() => {
    if (!switchedOn) setTaken(false);
  }, [switchedOn]);
  const wanted = switchedOn && !taken;
  const [deviceId, setDeviceId] = useState(readDevice);
  const [devices, setDevices] = useState<MediaDeviceInfo[]>([]);
  const [state, setState] = useState<MicrophoneState>('off');
  const [error, setError] = useState<MicrophoneError | ''>('');
  const session = useRef<Session | undefined>(undefined);
  const deviceRef = useRef(deviceId);

  useEffect(() => {
    try {
      localStorage.setItem(preferenceKey, JSON.stringify({ deviceId }));
    } catch {
      /* Storage may be unavailable. */
    }
  }, [deviceId]);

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
    setDevices(all.filter((d) => d.kind === 'audioinput' && d.deviceId));
  }, []);

  useEffect(() => {
    void listDevices();
    navigator.mediaDevices?.addEventListener?.('devicechange', listDevices);
    return () => navigator.mediaDevices?.removeEventListener?.('devicechange', listDevices);
  }, [listDevices]);

  const stopMicrophone = useCallback((s: Session) => {
    s.generation++;
    s.stream?.getTracks().forEach((track) => track.stop());
    s.stream = undefined;
    void s.context?.close().catch(() => {});
    s.context = undefined;
  }, []);

  const startMicrophone = useCallback(
    async (s: Session) => {
      stopMicrophone(s);
      const generation = s.generation;
      setError('');
      let stream: MediaStream;
      try {
        stream = await navigator.mediaDevices.getUserMedia({
          video: false,
          // Echo cancellation keeps the computer's own sound, played in this
          // tab, out of what the computer records.
          audio: {
            ...(deviceRef.current ? { deviceId: { exact: deviceRef.current } } : {}),
            channelCount: 1,
            echoCancellation: true,
            noiseSuppression: true,
            autoGainControl: true
          }
        });
      } catch (e) {
        if (generation !== s.generation) return;
        setError((e as DOMException)?.name === 'NotAllowedError' ? 'denied' : 'microphone');
        return;
      }
      if (generation !== s.generation || session.current !== s) {
        stream.getTracks().forEach((track) => track.stop());
        return;
      }
      // Labels appear once the microphone is allowed.
      void listDevices();
      s.stream = stream;
      try {
        const context = new AudioContext({ sampleRate: rate });
        s.context = context;
        const url = URL.createObjectURL(new Blob([worklet], { type: 'text/javascript' }));
        try {
          await context.audioWorklet.addModule(url);
        } finally {
          URL.revokeObjectURL(url);
        }
        if (generation !== s.generation) return;
        const node = new AudioWorkletNode(context, 'nanokvm-usb-microphone', {
          numberOfInputs: 1,
          numberOfOutputs: 0,
          channelCount: 1,
          channelCountMode: 'explicit'
        });
        node.port.onmessage = ({ data }: MessageEvent<ArrayBuffer>) => {
          if (generation !== s.generation) return;
          if (s.socket.readyState !== WebSocket.OPEN || s.socket.bufferedAmount > maxBuffered)
            return;
          s.socket.send(data);
        };
        context.createMediaStreamSource(stream).connect(node);
        // A context created without a user gesture may start suspended.
        await context.resume();
      } catch {
        if (generation !== s.generation) return;
        stopMicrophone(s);
        setError('microphone');
        return;
      }
      if (generation === s.generation) setError('');
    },
    [listDevices, stopMicrophone]
  );

  useEffect(() => {
    if (!available || !wanted) {
      setState('off');
      // Switched off: an old message goes; taken over by another browser: it stays.
      if (!switchedOn) setError('');
      return;
    }
    if (!window.isSecureContext || !navigator.mediaDevices?.getUserMedia) {
      setError('insecure');
      setState('off');
      return;
    }
    let active = true;
    let retry: number | undefined;
    const connect = () => {
      setState('connecting');
      const socket = new WebSocket(getBaseUrl('ws') + '/api/vm/usb/microphone');
      socket.binaryType = 'arraybuffer';
      socket.onopen = () => setError('');
      const s: Session = { socket, requested: false, generation: 0 };
      session.current = s;
      socket.onmessage = ({ data }: MessageEvent<string | ArrayBuffer>) => {
        if (data === 'off') {
          s.requested = false;
          stopMicrophone(s);
          setError('');
          setState('idle');
        } else if (data === 'on') {
          s.requested = true;
          setState('streaming');
          void startMicrophone(s);
        }
      };
      socket.onclose = (event) => {
        stopMicrophone(s);
        if (session.current === s) session.current = undefined;
        if (!active) return;
        if (event.code === 4001) {
          // Another browser has the microphone now.
          setError('taken');
          setTaken(true);
          return;
        }
        setError('connection');
        setState('connecting');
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
        stopMicrophone(s);
        s.socket.onmessage = null;
        s.socket.onclose = null;
        s.socket.close();
      }
    };
  }, [available, wanted, switchedOn, startMicrophone, stopMicrophone]);

  const selectDevice = (id: string) => {
    if (deviceRef.current === id) return;
    deviceRef.current = id;
    setDeviceId(id);
    const s = session.current;
    if (s?.requested) void startMicrophone(s);
  };

  return {
    available,
    wanted,
    deviceId,
    setDeviceId: selectDevice,
    devices,
    listDevices,
    state,
    error
  };
};
