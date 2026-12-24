import * as storage from './localstorage.ts';

const isDirectSupported = () => window.isSecureContext && !!window.VideoDecoder;

export function getDefaultVideoMode() {
  return isDirectSupported() ? 'direct' : window.RTCPeerConnection ? 'h264' : 'mjpeg';
}

// The player of a device transport, when this browser plays it.
export function deviceVideoMode(transport: unknown) {
  if (transport === 'direct') return isDirectSupported() ? 'direct' : null;
  if (transport === 'webrtc') return window.RTCPeerConnection ? 'h264' : null;
  return transport === 'mjpeg' ? 'mjpeg' : null;
}

export function getVideoMode() {
  const defaultVideoMode = getDefaultVideoMode();

  const cookieVideoMode = storage.getVideoMode();
  if (!cookieVideoMode || (cookieVideoMode === 'direct' && !isDirectSupported())) {
    return defaultVideoMode;
  }

  return ['direct', 'h264', 'mjpeg'].includes(cookieVideoMode) ? cookieVideoMode : defaultVideoMode;
}

// The player the remote console opens with in this browser, for the pages that show it before
// the console was opened: an administrator's follows the device transport, another user's own
// choice comes first.
export function consoleVideoMode(transport: unknown, admin: boolean) {
  const own = !admin && storage.getVideoMode() !== null;
  return (own ? null : deviceVideoMode(transport)) ?? getVideoMode();
}
