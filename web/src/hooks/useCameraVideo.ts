import { useEffect, useState, type RefObject } from 'react';

import { cameraVideoUrl, type CameraFormat } from '@/api/camera.ts';

// H.264 levels (level_idc) above the 3.1 browsers offer, highest first: 5.2 down to 3.2.
const LEVELS = [0x34, 0x33, 0x32, 0x2a, 0x29, 0x28, 0x20];

// The server passes the camera's stream on as it is and takes only a payload
// whose level is at least the camera's. Browsers offer level 3.1 for every
// profile, so each offered H.264 profile-level-id is raised to the highest
// level the browser's decoder reports for this format (never lowered). The
// browser's own description is left as it is.
const raiseLevels = async (sdp: string, format: CameraFormat) => {
  const capabilities = navigator.mediaCapabilities;
  if (!capabilities?.decodingInfo) return sdp;
  const ids = new Set(
    Array.from(sdp.matchAll(/profile-level-id=([0-9a-f]{6})/gi), (m) => m[1].toLowerCase())
  );
  let raised = sdp;
  for (const id of ids) {
    const offered = parseInt(id.slice(4), 16);
    for (const level of LEVELS) {
      if (level <= offered) break;
      const next = id.slice(0, 4) + level.toString(16).padStart(2, '0');
      const info = await capabilities
        .decodingInfo({
          type: 'webrtc',
          video: {
            contentType: `video/H264;profile-level-id=${next};packetization-mode=1`,
            width: format.width,
            height: format.height,
            framerate: format.fps,
            bitrate: 8_000_000
          }
        })
        .catch(() => undefined);
      if (!info?.supported) continue;
      raised = raised.replace(
        new RegExp(`profile-level-id=${id}`, 'gi'),
        `profile-level-id=${next}`
      );
      break;
    }
  }
  return raised;
};

// The camera's H.264 over WebRTC (GET /api/camera/video) into a <video>: the
// page offers to receive one video track, the server answers with the
// camera's stream as it is. While on, a lost connection is tried again after
// a pause; key changes (a new format) start a new connection. A browser that
// cannot receive the camera's profile and level is refused, and not retried.
export const useCameraVideo = (
  video: RefObject<HTMLVideoElement | null>,
  format: CameraFormat | undefined,
  key: string
) => {
  const [playing, setPlaying] = useState(false);
  const [refused, setRefused] = useState(false);
  const [attempt, setAttempt] = useState(0);
  const on = format?.codec === 'h264';

  useEffect(() => {
    if (!on || !format) return;
    let closed = false;
    let peer: RTCPeerConnection | undefined;
    let retry = 0;
    const socket = new WebSocket(cameraVideoUrl());
    const send = (event: string, data: unknown) => {
      if (socket.readyState === WebSocket.OPEN) socket.send(JSON.stringify({ event, data }));
    };
    const end = () => {
      closed = true;
      setPlaying(false);
      socket.close();
      peer?.close();
    };
    const again = () => {
      if (closed) return;
      end();
      retry = window.setTimeout(() => setAttempt((n) => n + 1), 2000);
    };
    const timer = window.setTimeout(again, 30000);
    let pending: RTCIceCandidateInit[] = [];
    let messages = Promise.resolve();
    socket.onmessage = ({ data }) => {
      messages = messages
        .then(async () => {
          if (closed) return;
          const message = JSON.parse(data);
          if (message.event === 'ice-servers') {
            const p = new RTCPeerConnection({ iceServers: message.data });
            peer = p;
            // The server takes candidates only after the offer.
            let offerSent = false;
            const early: RTCIceCandidateInit[] = [];
            p.onicecandidate = ({ candidate }) => {
              if (!candidate) return;
              if (offerSent) send('candidate', candidate.toJSON());
              else early.push(candidate.toJSON());
            };
            p.onconnectionstatechange = () => {
              if (p.connectionState === 'connected') window.clearTimeout(timer);
              else if (p.connectionState === 'failed' || p.connectionState === 'closed') again();
            };
            p.ontrack = ({ track }) => {
              if (track.kind !== 'video' || !video.current) return;
              video.current.srcObject = new MediaStream([track]);
            };
            p.addTransceiver('video', { direction: 'recvonly' });
            await p.setLocalDescription(await p.createOffer());
            const local = p.localDescription;
            if (closed || !local) return;
            send('offer', { type: local.type, sdp: await raiseLevels(local.sdp, format) });
            offerSent = true;
            early.forEach((candidate) => send('candidate', candidate));
          } else if (message.event === 'answer') {
            await peer?.setRemoteDescription(message.data);
            for (const candidate of pending) await peer?.addIceCandidate(candidate);
            pending = [];
          } else if (message.event === 'candidate') {
            if (peer?.remoteDescription) await peer.addIceCandidate(message.data);
            else pending.push(message.data);
          } else if (message.event === 'refused') {
            window.clearTimeout(timer);
            end();
            setRefused(true);
          }
        })
        .catch(again);
    };
    socket.onerror = again;
    socket.onclose = again;
    const element = video.current;
    const shown = () => setPlaying(true);
    element?.addEventListener('playing', shown);
    return () => {
      closed = true;
      window.clearTimeout(timer);
      window.clearTimeout(retry);
      element?.removeEventListener('playing', shown);
      socket.onmessage = null;
      socket.onerror = null;
      socket.onclose = null;
      socket.close();
      peer?.close();
      if (element) element.srcObject = null;
      setPlaying(false);
      setRefused(false);
    };
    // format is read through key: a new format is a new key.
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [video, on, key, attempt]);

  return { playing, refused };
};
