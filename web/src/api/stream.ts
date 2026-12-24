import { http } from '@/lib/http.ts';
import { getBaseUrl } from '@/lib/service.ts';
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

// The incident recorder (Video > Recorder): the last minutes of the stream in
// the device's memory. Times are milliseconds since 1970, sizes bytes.
export type RecorderClip = {
  id: number;
  codec: 'h264' | 'h265';
  width: number;
  height: number;
  start: number;
  end: number;
  bytes: number;
};

// A crash saved on the card; parts are the sizes of its files.
export type SavedCrash = {
  id: string;
  kind: 'bsod' | 'panic';
  time: number;
  parts: number[];
};

export type RecorderStatus = {
  enabled: boolean;
  held: boolean;
  state: 'off' | 'recording' | 'waiting' | 'held';
  error: string;
  // What the recorder takes on this device, what it may take now, and has.
  capacity: number;
  limit: number;
  used: number;
  bytes: number;
  clips: RecorderClip[];
  // Crashes on the screen are saved on the card; can_detect: what recognises
  // them is installed and on.
  save_crashes: boolean;
  can_detect: boolean;
  saving: boolean;
  save_error: string;
  saved: SavedCrash[];
};

export function getRecorder() {
  return http.request<RecorderStatus>({ method: 'get', url: '/api/stream/recorder' });
}

export function setRecorder(change: {
  enabled?: boolean;
  held?: boolean;
  clear?: boolean;
  save_crashes?: boolean;
}) {
  return http.post<RecorderStatus>('/api/stream/recorder', change);
}

// last: only that many seconds from the end of the clip; 0 for all of it.
export function recorderDownloadUrl(clip: number, last: number) {
  const query = new URLSearchParams({ clip: String(clip) });
  if (last > 0) query.set('last', String(last));
  return getBaseUrl('http') + '/api/stream/recorder/download?' + query;
}

// part counts from 1.
export function savedCrashUrl(id: string, part: number) {
  const query = new URLSearchParams({ id, part: String(part) });
  return getBaseUrl('http') + '/api/stream/recorder/saved/download?' + query;
}

export function deleteSavedCrash(id: string) {
  return http.post<RecorderStatus>('/api/stream/recorder/saved/delete', { id });
}
