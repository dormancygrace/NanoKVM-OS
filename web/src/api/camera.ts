import type { WatermarkSettings, WatermarkState } from '@/api/vm.ts';
import { http } from '@/lib/http.ts';
import { getBaseUrl } from '@/lib/service.ts';

// A USB camera on the port in the host role (server-cpp/src/video/camera.cpp).

export type CameraSummary = {
  present: boolean;
  name: string;
  audio: boolean;
  streaming: boolean;
  // counts format changes: a page reads the format again when it moves
  formatRevision: number;
  error: string;
  // the camera's watermark is on: the picture comes through the watermark
  // chain, H.264, as the camera sends it with the watermark on it
  watermark: boolean;
};

// h264: the camera's own stream (or the watermark chain's) over WebRTC; mjpeg: pictures over HTTP.
export type CameraCodec = 'h264' | 'mjpeg';
export type CameraFormat = { width: number; height: number; fps: number; codec: CameraCodec };
export type CameraSize = { width: number; height: number; fps: number[] };

export type CameraControl = {
  id: number;
  name: string;
  type: 'integer' | 'boolean' | 'menu' | 'button';
  min: number;
  max: number;
  step: number;
  defaultValue: number;
  value: number;
  inactive: boolean;
  readOnly: boolean;
  menu: { value: number; name: string }[];
};

export type MicControl = {
  numid: number;
  name: string;
  type: 'integer' | 'boolean';
  min: number;
  max: number;
  step: number;
  value: number;
};

export type CameraDetails = {
  name: string;
  codecs: { codec: CameraCodec; formats: CameraSize[] }[];
  formats: CameraSize[];
  format: CameraFormat;
  controls: CameraControl[];
  mic: MicControl[];
  error: string;
  watermark: boolean;
};

export function getCamera() {
  return http.get<CameraSummary>('/api/camera');
}

export function getCameraDetails() {
  return http.get<CameraDetails>('/api/camera/details');
}

export function setCameraFormat(format: CameraFormat) {
  return http.request<CameraDetails>({ method: 'put', url: '/api/camera/format', data: format });
}

export function setCameraControl(id: number, value: number) {
  return http.request<CameraDetails>({
    method: 'put',
    url: '/api/camera/control',
    data: { id, value }
  });
}

export function setMicControl(numid: number, value: number) {
  return http.request<CameraDetails>({
    method: 'put',
    url: '/api/camera/mic',
    data: { numid, value }
  });
}

// The camera's own watermark (not the video's): the same shape and rules as
// getWatermark and setWatermark.
export function getCameraWatermark() {
  return http.get<WatermarkState>('/api/camera/watermark');
}

export function setCameraWatermark(settings: WatermarkSettings) {
  return http.post<WatermarkState>('/api/camera/watermark', settings);
}

export const cameraStreamUrl = () => `${getBaseUrl('http')}/api/camera/mjpeg`;
export const cameraAudioUrl = () => `${getBaseUrl('ws')}/api/camera/audio`;
export const cameraVideoUrl = () => `${getBaseUrl('ws')}/api/camera/video`;
