import { useEffect, useState } from 'react';
import { useAtomValue } from 'jotai';

import { screenRecordingAtom } from '@/jotai/screen.ts';

const HIDDEN_STOP_DELAY = 5000;

// Whether the stream should stop: the tab has been hidden for 5 s and nothing
// records it. The device then stops encoding for nobody; the stream opens
// again as soon as the tab is shown.
export function useHiddenStop() {
  const recording = useAtomValue(screenRecordingAtom);
  const [stopped, setStopped] = useState(false);
  useEffect(() => {
    let timer: number | undefined;
    const update = () => {
      window.clearTimeout(timer);
      timer = undefined;
      if (recording || document.visibilityState === 'visible') setStopped(false);
      else timer = window.setTimeout(() => setStopped(true), HIDDEN_STOP_DELAY);
    };
    update();
    document.addEventListener('visibilitychange', update);
    return () => {
      window.clearTimeout(timer);
      document.removeEventListener('visibilitychange', update);
    };
  }, [recording]);
  return stopped;
}
