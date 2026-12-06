import { useCallback, useEffect, useRef, useState } from 'react';

import { cameraAudioUrl } from '@/api/camera.ts';
import { stereoOffer } from '@/lib/audio-sdp.ts';

type Connection = {
  socket: WebSocket;
  peer?: RTCPeerConnection;
  audio: HTMLAudioElement;
  timer?: number;
};

// The camera's microphone over WebRTC (GET /api/camera/audio): the page offers
// to receive one Opus track, the server answers. Plays while listening is on.
export const useCameraAudio = () => {
  const [listening, setListening] = useState(false);
  const [playing, setPlaying] = useState(false);
  const [error, setError] = useState('');
  const [volume, setVolume] = useState(80);
  const connection = useRef<Connection | undefined>(undefined);
  const volumeRef = useRef(volume);
  volumeRef.current = volume;

  const close = useCallback(() => {
    const c = connection.current;
    connection.current = undefined;
    if (!c) return;
    window.clearTimeout(c.timer);
    c.socket.onclose = null;
    c.socket.onerror = null;
    c.socket.onmessage = null;
    c.socket.close();
    c.peer?.close();
    c.audio.pause();
    c.audio.srcObject = null;
    setPlaying(false);
  }, []);

  const stop = useCallback(() => {
    close();
    setListening(false);
  }, [close]);

  const start = useCallback(() => {
    close();
    setError('');
    setListening(true);
    const audio = new Audio();
    audio.autoplay = true;
    audio.volume = volumeRef.current / 100;
    const socket = new WebSocket(cameraAudioUrl());
    const c: Connection = { socket, audio };
    connection.current = c;
    const fail = (reason: string) => {
      if (connection.current !== c) return;
      close();
      setError(reason);
      setListening(false);
    };
    c.timer = window.setTimeout(() => fail('timeout'), 30000);
    const send = (event: string, data: unknown) => {
      if (socket.readyState === WebSocket.OPEN) socket.send(JSON.stringify({ event, data }));
    };
    let pending: RTCIceCandidateInit[] = [];
    let messages = Promise.resolve();
    socket.onmessage = ({ data }) => {
      messages = messages
        .then(async () => {
          if (connection.current !== c) return;
          const message = JSON.parse(data);
          if (message.event === 'ice-servers') {
            const peer = new RTCPeerConnection({ iceServers: message.data });
            c.peer = peer;
            // The server takes candidates only after the offer.
            let offerSent = false;
            const early: RTCIceCandidateInit[] = [];
            peer.onicecandidate = ({ candidate }) => {
              if (!candidate) return;
              if (offerSent) send('candidate', candidate.toJSON());
              else early.push(candidate.toJSON());
            };
            peer.onconnectionstatechange = () => {
              if (peer.connectionState === 'connected') {
                window.clearTimeout(c.timer);
                setPlaying(true);
              } else if (peer.connectionState === 'failed' || peer.connectionState === 'closed')
                fail('connection');
            };
            peer.ontrack = ({ track, streams }) => {
              if (track.kind !== 'audio') return;
              audio.srcObject = streams[0] ?? new MediaStream([track]);
              void audio.play().catch(() => fail('playback'));
            };
            peer.addTransceiver('audio', { direction: 'recvonly' });
            const offer = await peer.createOffer();
            offer.sdp = stereoOffer(offer.sdp ?? '');
            await peer.setLocalDescription(offer);
            send('offer', peer.localDescription);
            offerSent = true;
            early.forEach((candidate) => send('candidate', candidate));
          } else if (message.event === 'answer') {
            await c.peer?.setRemoteDescription(message.data);
            for (const candidate of pending) await c.peer?.addIceCandidate(candidate);
            pending = [];
          } else if (message.event === 'candidate') {
            if (c.peer?.remoteDescription) await c.peer.addIceCandidate(message.data);
            else pending.push(message.data);
          } else if (message.event === 'error') fail('capture');
        })
        .catch(() => fail('signaling'));
    };
    socket.onerror = () => fail('signaling');
    socket.onclose = ({ code }) => fail(code === 4401 ? 'session' : 'closed');
  }, [close]);

  useEffect(() => {
    if (connection.current) connection.current.audio.volume = volume / 100;
  }, [volume]);

  useEffect(() => close, [close]);

  return { listening, playing, error, volume, setVolume, start, stop };
};
