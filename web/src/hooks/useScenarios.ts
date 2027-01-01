import { useEffect, useState } from 'react';

import { getComputerLogSettings } from '@/api/computer-log.ts';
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
  // the computer's log is received
  log: boolean;
  // the last request for it failed: ups or rtsp is an earlier answer
  stale: { ups: boolean; rtsp: boolean };
  // every answer an administrator is given has come
  known: boolean;
};

const interval = 15000;
const current = { ups: false, rtsp: false };

export const useScenarios = (admin: boolean): Scenarios => {
  const camera = useCameraPresent();
  const [ups, setUps] = useState<UpsStatus>();
  const [rtsp, setRtsp] = useState<RtspSettings>();
  const [log, setLog] = useState(false);
  const [stale, setStale] = useState(current);
  const [known, setKnown] = useState(false);

  useEffect(() => {
    if (!admin) return;
    let live = true;
    let pending = false;
    const read = async () => {
      if (pending) return;
      pending = true;
      // A request that failed leaves the last answer, marked as old: a card
      // does not go because the device was slow once.
      const [upsRsp, rtspRsp, logRsp] = await Promise.allSettled([
        http.request<UpsStatus>({
          method: 'get',
          url: '/api/extensions/ups/status?light=1',
          timeout: 8000
        }),
        getRtsp(),
        getComputerLogSettings()
      ]);
      pending = false;
      if (!live) return;
      const upsRead = upsRsp.status === 'fulfilled' && upsRsp.value.code === 0;
      const rtspRead = rtspRsp.status === 'fulfilled' && rtspRsp.value.code === 0;
      if (upsRead) setUps(upsRsp.value.data);
      if (rtspRead) setRtsp(rtspRsp.value.data);
      if (logRsp.status === 'fulfilled' && logRsp.value.code === 0)
        setLog(logRsp.value.data.mode !== 'off');
      setStale({ ups: !upsRead, rtsp: !rtspRead });
      setKnown(true);
    };
    void read();
    const stop = pollWhileVisible(() => void read(), interval);
    return () => {
      live = false;
      stop();
    };
  }, [admin]);

  return admin
    ? { ups, rtsp, camera, log, stale, known }
    : { camera, log: false, stale: current, known: false };
};
