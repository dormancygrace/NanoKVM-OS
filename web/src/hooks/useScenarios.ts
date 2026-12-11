import { useEffect, useState } from 'react';

import type { UpsStatus } from '@/api/extensions/netsvc.ts';
import { getRtsp, type RtspSettings } from '@/api/stream.ts';
import { http } from '@/lib/http.ts';
import { pollWhileVisible } from '@/lib/visible-poll.ts';

import { useCameraPresent } from './useCameraPresent.ts';

// What the device is used for besides the remote console: a UPS it reads, a
// stream it gives to other programs, a camera on its port. Each is a card of
// the overview and an entry of the navigation while it is in use.
export type Scenarios = {
  // undefined: not known yet (or not an administrator's to know)
  ups?: UpsStatus;
  rtsp?: RtspSettings;
  camera: boolean;
  // every answer an administrator is given has come
  known: boolean;
};

const interval = 15000;

export const useScenarios = (admin: boolean): Scenarios => {
  const camera = useCameraPresent();
  const [ups, setUps] = useState<UpsStatus>();
  const [rtsp, setRtsp] = useState<RtspSettings>();
  const [known, setKnown] = useState(false);

  useEffect(() => {
    if (!admin) return;
    let live = true;
    let pending = false;
    const read = async () => {
      if (pending) return;
      pending = true;
      // A request that failed leaves the last answer: a card does not go
      // because the device was slow once.
      const [upsRsp, rtspRsp] = await Promise.allSettled([
        http.request<UpsStatus>({
          method: 'get',
          url: '/api/extensions/ups/status?light=1',
          timeout: 8000
        }),
        getRtsp()
      ]);
      pending = false;
      if (!live) return;
      if (upsRsp.status === 'fulfilled' && upsRsp.value.code === 0) setUps(upsRsp.value.data);
      if (rtspRsp.status === 'fulfilled' && rtspRsp.value.code === 0) setRtsp(rtspRsp.value.data);
      setKnown(true);
    };
    void read();
    const stop = pollWhileVisible(() => void read(), interval);
    return () => {
      live = false;
      stop();
    };
  }, [admin]);

  return admin ? { ups, rtsp, camera, known } : { camera, known: false };
};
