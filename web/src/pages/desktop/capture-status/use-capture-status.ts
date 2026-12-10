import { useEffect, useRef, useState } from 'react';

import { client } from '@/lib/websocket.ts';

import {
  CAPTURE_STATUS_EVENT,
  isHdmiSignalLost,
  parseCaptureStatusMessage,
  shouldAcceptCaptureStatus,
  type CaptureStatus
} from './model';
import { createCaptureStatusGate } from './status-gate';

export function useCaptureStatus(activeVideoMode: string) {
  const [display, setDisplay] = useState({
    captureStatus: null as CaptureStatus | null,
    hideVideo: false
  });
  // The server sends a mode's status only when it changes, so keep the latest
  // of every mode: after a switch the new mode starts from its current status.
  const latestByModeRef = useRef(new Map<string, CaptureStatus>());
  const acceptActiveRef = useRef<((status: CaptureStatus) => void) | null>(null);

  useEffect(
    () =>
      client.on(CAPTURE_STATUS_EVENT, (message) => {
        const status = parseCaptureStatusMessage(message);
        const latest = status ? (latestByModeRef.current.get(status.mode) ?? null) : null;
        if (!status || !shouldAcceptCaptureStatus(latest, status)) {
          return;
        }

        latestByModeRef.current.set(status.mode, status);
        acceptActiveRef.current?.(status);
      }),
    []
  );

  useEffect(() => {
    setDisplay({ captureStatus: null, hideVideo: false });

    if (!activeVideoMode) {
      return;
    }

    const gate = createCaptureStatusGate((captureStatus) => {
      setDisplay(({ hideVideo }) => ({
        captureStatus,
        // Recovery can report intermediate errors before a successful capture.
        hideVideo: captureStatus !== null && (hideVideo || isHdmiSignalLost(captureStatus))
      }));
    });
    acceptActiveRef.current = (status) => {
      if (status.mode === activeVideoMode) gate.accept(status);
    };
    const current = latestByModeRef.current.get(activeVideoMode);
    if (current) gate.accept(current);
    return () => {
      acceptActiveRef.current = null;
      gate.dispose();
    };
  }, [activeVideoMode]);

  return display;
}
