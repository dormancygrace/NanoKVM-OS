import { useCallback, useEffect, useRef, useState } from 'react';

import { getTerminalSessions, type TerminalSession } from '@/api/terminal.ts';
import { getVirtualDevice, usbCompositionChangedEvent } from '@/api/virtual-device.ts';

// What the terminal offers besides a shell: the USB serial console, where
// the USB composition has one, and the shells that are running.
export function useTerminals() {
  const [serialEnabled, setSerialEnabled] = useState(false);
  const [sessions, setSessions] = useState<TerminalSession[]>([]);
  const [maxSessions, setMaxSessions] = useState(0);
  const requestGeneration = useRef(0);
  const refresh = useCallback(async () => {
    const generation = ++requestGeneration.current;
    const [device, shells] = await Promise.allSettled([getVirtualDevice(), getTerminalSessions()]);
    if (generation !== requestGeneration.current) return;
    setSerialEnabled(
      device.status === 'fulfilled' && device.value.code === 0 && device.value.data?.serial === true
    );
    const list =
      shells.status === 'fulfilled' && shells.value.code === 0 ? shells.value.data : null;
    setSessions(list?.sessions ?? []);
    setMaxSessions(list?.max ?? 0);
  }, []);

  useEffect(() => {
    void refresh();
    const changed = () => {
      void refresh();
    };
    window.addEventListener(usbCompositionChangedEvent, changed);
    return () => {
      requestGeneration.current += 1;
      window.removeEventListener(usbCompositionChangedEvent, changed);
    };
  }, [refresh]);

  return { serialEnabled, sessions, maxSessions, refresh };
}
