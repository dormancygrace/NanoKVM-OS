import { useEffect, useRef, useState } from 'react';

import { client } from '@/lib/websocket.ts';

import {
  CAPTURE_NO_HDMI,
  CAPTURE_STATUS_EVENT,
  CaptureStatus,
  parseCaptureStatusMessage,
  shouldAcceptCaptureStatus
} from './model';
import { createCaptureStatusGate } from './status-gate';

export function useCaptureStatus(activeVideoMode: string) {
  const [display, setDisplay] = useState({
    captureStatus: null as CaptureStatus | null,
    hideVideo: false
  });
  const latestStatusRef = useRef<CaptureStatus | null>(null);

  useEffect(() => {
    latestStatusRef.current = null;
    setDisplay({ captureStatus: null, hideVideo: false });

    if (!activeVideoMode) {
      return;
    }

    const gate = createCaptureStatusGate((captureStatus) => {
      setDisplay(({ hideVideo }) => ({
        captureStatus,
        // Recovery can report intermediate errors before a successful capture.
        hideVideo: captureStatus !== null && (hideVideo || captureStatus.result === CAPTURE_NO_HDMI)
      }));
    });
    const unsubscribe = client.on(CAPTURE_STATUS_EVENT, (message) => {
      const status = parseCaptureStatusMessage(message);
      if (!status || status.mode !== activeVideoMode) {
        return;
      }
      if (!shouldAcceptCaptureStatus(latestStatusRef.current, status)) {
        return;
      }

      latestStatusRef.current = status;
      gate.accept(status);
    });
    return () => {
      unsubscribe();
      gate.dispose();
    };
  }, [activeVideoMode]);

  return display;
}
