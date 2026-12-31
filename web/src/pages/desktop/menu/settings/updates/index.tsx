import { useCallback, useEffect, useRef, useState } from 'react';
import { Alert, Button, Popconfirm, Select, Switch } from 'antd';
import { useSetAtom } from 'jotai';
import { useTranslation } from 'react-i18next';

import {
  setUpdateTrialEnabled,
  type Components,
  type UpdateNotice,
  type UpdateTrial
} from '@/api/updates.ts';
import { http } from '@/lib/http';
import { interfaceUpdated } from '@/lib/retryable-lazy';
import { showRequestError } from '@/lib/show-request-error.ts';
import { trialActive } from '@/lib/update-trial.ts';
import { pollWhileVisible } from '@/lib/visible-poll.ts';
import { updateNoticeAtom, updateTrialAtom } from '@/jotai/updates.ts';
import { SettingRow } from '@/components/ui/settings.tsx';
import { UpdateTrialActions, UpdateTrialText } from '@/components/update-trial.tsx';

import { UpdateCard, type APKState } from './card';
import { ComponentList, Fold } from './components';
import { EmmcInstall } from './emmc';
import { OfflineUpdate } from './offline';

type State = {
  apk?: APKState;
  installed: { version: string };
  components?: Components;
  notice?: UpdateNotice;
  trial?: UpdateTrial;
  channel?: {
    channel: string;
    available: boolean;
    rollbackAvailable?: boolean;
    offlineAvailable?: boolean;
  };
};

// System > Updates: the update card first, then the installed components and
// the update channel, both folded.
export const Updates = () => {
  const { t } = useTranslation();
  const [state, setState] = useState<State | null>(null);
  const [busy, setBusy] = useState(false);
  const [installing, setInstalling] = useState(false);
  const [reconnecting, setReconnecting] = useState(false);
  const mounted = useRef(false);
  const generation = useRef(0);
  const pending = useRef(0);
  const setNotice = useSetAtom(updateNoticeAtom);
  const setTrial = useSetAtom(updateTrialAtom);

  const refresh = useCallback(async () => {
    if (!mounted.current) return;
    const request = ++generation.current;
    pending.current++;
    try {
      const rsp = await http.get<State>('/api/os/update');
      if (request !== generation.current) return;
      if (rsp.code === 0) {
        setState(rsp.data);
        // Keep the settings badge in step with what this page shows.
        if (rsp.data.notice) setNotice(rsp.data.notice);
        if (rsp.data.trial) setTrial({ ...rsp.data.trial, receivedAt: Date.now() });
        setReconnecting(false);
      }
    } catch {
      if (request === generation.current) setReconnecting(true);
    } finally {
      pending.current--;
    }
  }, [setNotice, setTrial]);
  useEffect(() => {
    const requests = generation;
    mounted.current = true;
    void refresh();
    const stopPolling = pollWhileVisible(() => {
      if (pending.current === 0) void refresh();
    }, 3000);
    return () => {
      mounted.current = false;
      requests.current++;
      stopPolling();
    };
  }, [refresh]);

  async function action(name: string, data?: unknown) {
    setBusy(true);
    try {
      const rsp = await http.post(`/api/os/update/${name}`, data);
      if (rsp.code !== 0) showRequestError(rsp);
      await refresh();
    } catch (error) {
      showRequestError(error, 'settings.updates.requestFailed');
    } finally {
      setBusy(false);
    }
  }

  async function setTrialEnabled(enabled: boolean) {
    setBusy(true);
    try {
      const rsp = await setUpdateTrialEnabled(enabled);
      if (rsp.code !== 0) showRequestError(rsp);
      await refresh();
    } catch (error) {
      showRequestError(error, 'settings.updates.requestFailed');
    } finally {
      setBusy(false);
    }
  }

  const apkState = state?.apk?.state;
  const installedVersion = state?.installed.version;

  useEffect(() => {
    if (busy || apkState !== 'installed') return;
    // The browser keeps running the old bundle after APK replaces the web files.
    let active = true;
    void interfaceUpdated().then((updated) => {
      if (active && updated) window.location.reload();
    });
    return () => {
      active = false;
    };
  }, [apkState, busy, installedVersion]);

  const trial = state?.trial;
  const onTrial = trialActive(trial);
  const working =
    busy ||
    installing ||
    onTrial ||
    ['checking', 'installing', 'rebooting'].includes(apkState || '');
  return (
    <div className="space-y-4">
      <p className="text-fg-muted mt-0 text-sm">{t('settings.updates.description')}</p>
      {reconnecting && <Alert type="info" title={t('settings.updates.reconnecting')} />}
      {onTrial && (
        <Alert
          type="warning"
          showIcon
          title={t('settings.updates.trial.title')}
          description={
            <div className="space-y-3">
              <UpdateTrialText />
              <UpdateTrialActions />
            </div>
          }
        />
      )}
      {!onTrial && trial?.last === 'undone' && (
        <Alert
          type="info"
          showIcon
          title={t('settings.updates.trial.undone')}
          description={t('settings.updates.trial.undoneDescription')}
        />
      )}
      {trial?.bootFilesFailed && (
        <Alert type="error" showIcon title={t('settings.updates.trial.bootFilesFailed')} />
      )}
      {trial?.failedKernel && (
        <Alert
          type="warning"
          showIcon
          title={t('settings.updates.trial.kernelFailed', { version: trial.failedKernel })}
          description={t('settings.updates.trial.kernelFailedDescription')}
        />
      )}
      {state?.channel?.channel === 'beta' && (
        <Alert type="warning" title={t('settings.updates.channel.warning')} />
      )}
      {state?.channel?.rollbackAvailable && !onTrial && (
        <Alert
          type="warning"
          title={t('settings.updates.channel.rollbackDescription')}
          action={
            <Popconfirm
              title={t('settings.updates.channel.rollbackConfirm')}
              onConfirm={() => action('apk/rollback')}
              disabled={working}
            >
              <Button disabled={working}>{t('settings.updates.channel.rollback')}</Button>
            </Popconfirm>
          }
        />
      )}
      {state && (
        <UpdateCard
          version={state.installed.version}
          apk={state.apk}
          notice={state.notice}
          components={state.components}
          trial={trial}
          busy={busy || installing || onTrial}
          action={action}
          onChange={refresh}
        >
          {state.channel?.offlineAvailable && (
            <OfflineUpdate disabled={working} onBusy={setBusy} onChange={refresh} />
          )}
        </UpdateCard>
      )}
      <EmmcInstall disabled={working} onBusy={setInstalling} />
      {state && (
        <Fold title={t('settings.updates.components.title')}>
          <ComponentList components={state.components} />
        </Fold>
      )}
      {state?.channel && (
        <Fold title={t('settings.updates.advanced')}>
          <SettingRow
            label={t('settings.updates.channel.title')}
            description={t('settings.updates.channel.description')}
          >
            <Select
              aria-label={t('settings.updates.channel.title')}
              value={state.channel.channel}
              disabled={!state.channel.available || working}
              options={
                state.channel.available
                  ? [
                      { value: 'stable', label: t('settings.updates.channel.stable') },
                      { value: 'beta', label: t('settings.updates.channel.beta') }
                    ]
                  : [{ value: 'custom', label: t('settings.updates.channel.custom') }]
              }
              onChange={(channel) => action('channel', { channel })}
              className="min-w-36"
            />
          </SettingRow>
          {trial && trial.unavailable !== 'unsupported' && (
            <SettingRow
              label={t('settings.updates.trial.setting')}
              description={t('settings.updates.trial.settingDescription')}
              htmlFor="update-trial"
            >
              <Switch
                id="update-trial"
                aria-describedby="update-trial-description"
                checked={trial.enabled}
                disabled={working}
                onChange={(enabled) => void setTrialEnabled(enabled)}
              />
            </SettingRow>
          )}
        </Fold>
      )}
    </div>
  );
};
