import { useEffect, useState } from 'react';

import { getCamera } from '@/api/camera.ts';
import { pollWhileVisible } from '@/lib/visible-poll.ts';

// Whether a USB camera is on the port in the host role: its page is offered
// while one is attached.
export const useCameraPresent = () => {
  const [present, setPresent] = useState(false);

  useEffect(() => {
    let live = true;
    const refresh = () =>
      getCamera()
        .then((rsp) => live && setPresent(rsp.code === 0 && rsp.data.present))
        .catch(() => undefined);
    void refresh();
    const stop = pollWhileVisible(() => void refresh(), 10000);
    return () => {
      live = false;
      stop();
    };
  }, []);

  return present;
};
