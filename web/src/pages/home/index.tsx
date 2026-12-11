import { lazy, Suspense, useEffect, useState } from 'react';
import { Spin } from 'antd';
import { useAtom } from 'jotai';
import { Navigate } from 'react-router-dom';

import { http } from '@/lib/http';
import type { LiveStatus } from '@/lib/live-poll.ts';
import type { Branding } from '@/jotai/branding';
import { brandingAtom } from '@/jotai/branding';

const Desktop = lazy(() => import('../desktop').then((module) => ({ default: module.Desktop })));

const Loading = () => (
  <div className="flex h-screen items-center justify-center">
    <Spin size="large" />
  </div>
);

// What opens after the sign-in is a setting of the device. The remote screen
// is not mounted before the answer: it would start a video session only to
// drop it. A device that does not answer opens the screen, as it always did.
// Set to choose by itself, it opens the overview while the capture is off:
// there is no screen to show then.
export const Home = () => {
  const [branding, setBranding] = useAtom(brandingAtom);
  const [failed, setFailed] = useState(false);
  // Select a destination once per visit. Editing the preference in Settings
  // must not unmount an active console or interrupt its recorder.
  const [startPage, setStartPage] = useState(branding.startPage);
  const known = startPage !== undefined;
  const auto = startPage === 'auto';
  // with the start page left to the device: whether its capture is on
  const [capture, setCapture] = useState<boolean>();

  useEffect(() => {
    if (known) return;
    let active = true;
    http
      .get<Branding>('/api/branding')
      .then((rsp) => {
        if (!active) return;
        if (rsp.code === 0 && rsp.data.startPage) {
          setStartPage(rsp.data.startPage);
          setBranding(rsp.data);
        } else setFailed(true);
      })
      .catch(() => active && setFailed(true));
    return () => {
      active = false;
    };
  }, [known, setBranding]);

  useEffect(() => {
    if (!auto) return;
    let active = true;
    http
      .get<LiveStatus>('/api/vm/live-status')
      // an answer that does not say opens the screen
      .then((rsp) => active && setCapture(rsp.code !== 0 || rsp.data.hdmi?.enabled !== false))
      .catch(() => active && setCapture(true));
    return () => {
      active = false;
    };
  }, [auto]);

  if (!known && !failed) return <Loading />;
  if (auto && capture === undefined) return <Loading />;
  if (startPage === 'overview' || (auto && capture === false))
    return <Navigate to="/overview" replace />;
  return (
    <Suspense fallback={<Loading />}>
      <Desktop />
    </Suspense>
  );
};
