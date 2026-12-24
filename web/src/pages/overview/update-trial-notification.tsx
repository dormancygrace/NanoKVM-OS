import { useEffect, useRef, useState } from 'react';
import { useAuth } from '@/contexts/auth.ts';
import { notification } from 'antd';
import { useAtom } from 'jotai';
import { useTranslation } from 'react-i18next';
import { useLocation } from 'react-router-dom';

import { getUpdateTrial } from '@/api/updates.ts';
import { interfaceUpdated } from '@/lib/retryable-lazy';
import { setUndoneUpdateSeen, trialActive, undoneUpdateSeen } from '@/lib/update-trial.ts';
import { pollWhileVisible } from '@/lib/visible-poll.ts';
import { updateTrialAtom } from '@/jotai/updates.ts';
import { UpdateTrialActions, UpdateTrialText } from '@/components/update-trial.tsx';

const TRIAL_KEY = 'nanokvm-os-update-trial';
const UNDONE_KEY = 'nanokvm-os-update-undone';
// The state is a few small files on the device.
const IDLE_MS = 60 * 1000;
const ACTIVE_MS = 4000;
// A closed notice comes back for the last minutes.
const LAST_SECONDS = 180;

// An installed update waits here for an administrator to keep it, wherever in
// the interface they are; without that the device restarts into the version
// it ran before.
export const UpdateTrialNotification = () => {
  const { t } = useTranslation();
  const { account } = useAuth();
  const isAdmin = account.role === 'admin';
  const [trial, setTrial] = useAtom(updateTrialAtom);
  const [api, contextHolder] = notification.useNotification();
  const active = isAdmin && trialActive(trial);
  const phase =
    trial?.state === 'waiting' && trial.remaining <= LAST_SECONDS ? 'last' : (trial?.state ?? '');
  const [closed, setClosed] = useState('');
  // The Updates page shows the same itself.
  const onPage = useLocation().pathname.endsWith('/settings/system-updates');
  const shown = active && !onPage && closed !== phase;

  useEffect(() => {
    if (!isAdmin) return;
    let stopped = false;
    let pending = false;
    const refresh = async () => {
      if (pending) return;
      pending = true;
      try {
        const rsp = await getUpdateTrial();
        if (!stopped && rsp.code === 0) setTrial({ ...rsp.data, receivedAt: Date.now() });
      } catch {
        /* The device restarts services, or itself: keep the last known state. */
      } finally {
        pending = false;
      }
    };
    void refresh();
    const stop = pollWhileVisible(() => void refresh(), active ? ACTIVE_MS : IDLE_MS);
    return () => {
      stopped = true;
      stop();
    };
  }, [isAdmin, active, setTrial]);

  useEffect(() => {
    if (!shown) {
      api.destroy(TRIAL_KEY);
      return;
    }
    api.warning({
      key: TRIAL_KEY,
      title: t('settings.updates.trial.title'),
      description: <UpdateTrialText />,
      actions: <UpdateTrialActions />,
      placement: 'topRight',
      duration: 0,
      onClose: () => setClosed(phase)
    });
  }, [shown, phase, api, t]);

  // The previous version is back: so is its interface.
  const wasActive = useRef(false);
  useEffect(() => {
    if (wasActive.current && !active)
      void interfaceUpdated().then((updated) => updated && window.location.reload());
    wasActive.current = active;
    if (!active) setClosed('');
  }, [active]);

  const undone = isAdmin && !active && trial?.last === 'undone' ? trial.lastId : '';
  useEffect(() => {
    if (!undone || undoneUpdateSeen(undone)) {
      api.destroy(UNDONE_KEY);
      return;
    }
    api.info({
      key: UNDONE_KEY,
      title: t('settings.updates.trial.undone'),
      description: t('settings.updates.trial.undoneDescription'),
      placement: 'topRight',
      duration: 0,
      onClose: () => setUndoneUpdateSeen(undone)
    });
  }, [undone, api, t]);

  return <>{contextHolder}</>;
};
