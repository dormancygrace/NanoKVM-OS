import { http } from '@/lib/http.ts';
import type { DeviceTiming } from '@/pages/desktop/screen/delay-meter.ts';

// Never cache this: another viewer may have started or stopped the encoder.
export function getEncoderState() {
  return http.request<EncoderState>({ method: 'get', url: '/api/stream/state', timeout: 4000 });
}

// The device's part of the delay, averaged over the last second.
export function getStreamTiming() {
  return http.request<DeviceTiming>({ method: 'get', url: '/api/stream/timing', timeout: 4000 });
}

// enable/disable frame detect
export function updateFrameDetect(enabled: boolean) {
  const data = {
    enabled
  };
  return http.post('/api/stream/mjpeg/detect', data);
}

// pause frame detect for a while (prevent a black screen when opening the page for the first time)
export function stopFrameDetect(duration: number) {
  const data = {
    duration
  };
  return http.post('/api/stream/mjpeg/detect/stop', data);
}

// Only an explicit user action may replace the shared encoder codec.
export function selectEncoderCodec(codec: 'h264' | 'h265') {
  return http.post<null>('/api/stream/state', { codec });
}

type EncoderState = { active: boolean; selected: boolean; codec: 'h264' | 'h265' | '' };

// The RTSP stream (Video > RTSP): off by default; the password is generated.
export type RtspSettings = {
  enabled: boolean;
  port: number;
  path: string;
  // The USB camera's H.264 (with the watermark when it is on).
  cameraPath: string;
  username: string;
  password: string;
  running: boolean;
  error: string;
  streaming: boolean;
};

export function getRtsp() {
  return http.request<RtspSettings>({ method: 'get', url: '/api/stream/rtsp' });
}

export function setRtsp(change: { enabled?: boolean; port?: number; newPassword?: boolean }) {
  return http.post<RtspSettings>('/api/stream/rtsp', change);
}
