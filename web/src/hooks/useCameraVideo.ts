import { useEffect, useState, type RefObject } from 'react';

import { cameraVideoUrl } from '@/api/camera.ts';

// The camera's H.264 over WebRTC (GET /api/camera/video) into a <video>: the
// page offers to receive one video track, the server answers with the
// camera's stream as it is. While on, a lost connection is tried again after
// a pause; key changes (a new format) start a new connection.
export const useCameraVideo = (
  video: RefObject<HTMLVideoElement | null>,
  on: boolean,
  key: string
) => {
  const [playing, setPlaying] = useState(false);
  const [attempt, setAttempt] = useState(0);

  useEffect(() => {
    if (!on) return;
    let closed = false;
    let peer: RTCPeerConnection | undefined;
    let retry = 0;
    const socket = new WebSocket(cameraVideoUrl());
    const send = (event: string, data: unknown) => {
      if (socket.readyState === WebSocket.OPEN) socket.send(JSON.stringify({ event, data }));
    };
    const again = () => {
      if (closed) return;
      closed = true;
      setPlaying(false);
      socket.close();
      peer?.close();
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
            send('offer', p.localDescription);
            offerSent = true;
            early.forEach((candidate) => send('candidate', candidate));
          } else if (message.event === 'answer') {
            await peer?.setRemoteDescription(message.data);
            for (const candidate of pending) await peer?.addIceCandidate(candidate);
            pending = [];
          } else if (message.event === 'candidate') {
            if (peer?.remoteDescription) await peer.addIceCandidate(message.data);
            else pending.push(message.data);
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
    };
  }, [video, on, key, attempt]);

  return playing;
};
