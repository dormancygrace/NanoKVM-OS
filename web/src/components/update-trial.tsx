import { useEffect, useState } from 'react';
import { Button, Popconfirm, Spin } from 'antd';
import { useAtomValue, useSetAtom } from 'jotai';
import { useTranslation } from 'react-i18next';

import { endUpdateTrial } from '@/api/updates.ts';
import { showRequestError } from '@/lib/show-request-error.ts';
import { formatRemaining } from '@/lib/update-trial.ts';
import { updateTrialAtom } from '@/jotai/updates.ts';

// The seconds left to keep the update, counted down between the polls.
const useRemaining = () => {
  const trial = useAtomValue(updateTrialAtom);
  const [now, setNow] = useState(() => Date.now());
  useEffect(() => {
    if (trial?.state !== 'waiting') return;
    const timer = window.setInterval(() => setNow(Date.now()), 1000);
    return () => window.clearInterval(timer);
  }, [trial?.state]);
  if (!trial) return 0;
  const passed = Math.max(0, now - trial.receivedAt);
  return Math.max(0, Math.ceil(trial.remaining - passed / 1000));
};

export const UpdateTrialText = () => {
  const { t } = useTranslation();
  const trial = useAtomValue(updateTrialAtom);
  const remaining = useRemaining();
  if (trial?.state === 'waiting')
    return (
      <div className="tabular-nums">
        {t('settings.updates.trial.waiting', { time: formatRemaining(remaining) })}{' '}
        {t(`settings.updates.trial.${trial.settingsStay ? 'settingsStay' : 'settingsUndone'}`)}
      </div>
    );
  if (trial?.state !== 'applying' && trial?.state !== 'keeping' && trial?.state !== 'undoing')
    return null;
  return (
    <div className="flex items-center gap-2">
      <Spin size="small" />
      {t(`settings.updates.trial.${trial.state}`)}
    </div>
  );
};

export const UpdateTrialActions = () => {
  const { t } = useTranslation();
  const trial = useAtomValue(updateTrialAtom);
  const setTrial = useSetAtom(updateTrialAtom);
  const [busy, setBusy] = useState(false);
  if (trial?.state !== 'waiting') return null;

  async function end(keep: boolean) {
    setBusy(true);
    try {
      const rsp = await endUpdateTrial(keep);
      if (rsp.code !== 0) return showRequestError(rsp);
      setTrial((current) => current && { ...current, state: keep ? 'keeping' : 'undoing' });
    } catch (error) {
      showRequestError(error, 'settings.updates.requestFailed');
    } finally {
      setBusy(false);
    }
  }

  return (
    <div className="flex flex-wrap gap-2">
      <Button type="primary" size="small" disabled={busy} onClick={() => void end(true)}>
        {t('settings.updates.trial.keep')}
      </Button>
      <Popconfirm
        title={t('settings.updates.trial.undoConfirm')}
        description={t(
          `settings.updates.trial.${trial.settingsStay ? 'settingsStay' : 'settingsUndone'}`
        )}
        onConfirm={() => void end(false)}
        disabled={busy}
      >
        <Button size="small" disabled={busy}>
          {t('settings.updates.trial.undo')}
        </Button>
      </Popconfirm>
    </div>
  );
};
