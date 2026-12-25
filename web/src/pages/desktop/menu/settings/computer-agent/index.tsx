import { useEffect, useRef, useState } from 'react';
import { Alert, Button, Popconfirm, Switch } from 'antd';
import { DownloadIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';
import { Link } from 'react-router-dom';

import {
  getComputerAgent,
  removeComputerAgent,
  setComputerAgent,
  type ComputerAgentSettings,
  type ComputerAgentState
} from '@/api/computer-agent.ts';
import { reset as resetUsb } from '@/api/hid.ts';
import { newerVersion } from '@/lib/host-sensors.ts';
import { refreshLiveStatus } from '@/lib/live-status.ts';
import { showRequestError } from '@/lib/show-request-error.ts';
import { pollWhileVisible } from '@/lib/visible-poll.ts';
import { confirmAction } from '@/components/ui/confirm.ts';
import { Panel, SettingRow, SettingsSection, StatusBadge } from '@/components/ui/settings.tsx';
import { settingsPath } from '@/pages/overview/paths.ts';

import { HostSensorsSections } from '../host-sensors/index.tsx';
import { useHostSensorsSettings } from '../host-sensors/state.ts';

const systems = { windows: 'Windows', macos: 'macOS', linux: 'Linux' };
const switches = ['clipboard', 'files', 'terminal'] as const;

// Computer > NanoKVM OS Agent: the program on the computer that shares its
// clipboard, takes files, opens a terminal and sends the computer's sensors
// (docs/COMPUTER-AGENT.md).
export const ComputerAgentPage = () => {
  const { t } = useTranslation('translation', { keyPrefix: 'settings.computerAgent' });
  const [state, setState] = useState<ComputerAgentState>();
  const sensors = useHostSensorsSettings();
  const [saving, setSaving] = useState<keyof ComputerAgentSettings>();
  // An answer asked for before a change does not undo it on the page.
  const generation = useRef(0);

  useEffect(() => {
    let disposed = false;
    const poll = async () => {
      const asked = generation.current;
      try {
        const rsp = await getComputerAgent();
        if (!disposed && asked === generation.current && rsp.code === 0) setState(rsp.data);
      } catch {
        // The last state stays until the next answer.
      }
    };
    void poll();
    const stop = pollWhileVisible(() => void poll(), 2000);
    return () => {
      disposed = true;
      stop();
    };
  }, []);

  async function change(name: keyof ComputerAgentSettings, on: boolean) {
    generation.current++;
    setSaving(name);
    try {
      const rsp = await setComputerAgent({ [name]: on });
      if (rsp.code === 0) setState(rsp.data);
      else showRequestError(rsp);
      void refreshLiveStatus({ force: true });
    } catch (error) {
      showRequestError(error);
    } finally {
      generation.current++;
      setSaving(undefined);
    }
  }

  const removeAgent = () =>
    confirmAction({
      title: t('removal.confirm'),
      content: t(system === 'windows' ? 'removal.windowsText' : 'removal.text'),
      okText: t('removal.button'),
      danger: true,
      onConfirm: async () => {
        generation.current++;
        try {
          const rsp = await removeComputerAgent();
          if (rsp.code === 0) setState(rsp.data);
          else showRequestError(rsp);
        } catch (error) {
          showRequestError(error);
        } finally {
          generation.current++;
        }
      }
    });

  // The computer gets the disk with the setup when its USB devices reconnect.
  const [reconnecting, setReconnecting] = useState(false);
  async function reconnectUsb() {
    setReconnecting(true);
    try {
      const rsp = await resetUsb();
      if (rsp.code !== 0) showRequestError(rsp);
    } catch (error) {
      showRequestError(error);
    } finally {
      setReconnecting(false);
    }
  }

  const connected = state?.status.connected ?? false;
  const system = state?.status.system;
  const setup = sensors.state;
  const disk = setup?.disk;
  const onDisk = disk?.attached && !disk.stale;
  const sensorsHint = !state
    ? undefined
    : !state.usb
      ? t('sensorsUsbOff')
      : !connected
        ? t('sensorsWaiting')
        : !state.ours
          ? t('otherProgram')
          : undefined;
  return (
    <div className="space-y-6">
      <p className="text-fg-muted m-0 text-sm">{t('about')}</p>
      {state && !state.usb && (
        <Alert
          type="info"
          showIcon
          title={t('usbOff')}
          description={
            <>
              {t('usbOffHint')} <Link to={settingsPath('usb-composition')}>{t('usbOpen')}</Link>
            </>
          }
        />
      )}
      {state?.usb && (
        <SettingsSection title={t('connection')}>
          <Panel className="space-y-3 text-sm">
            <div className="flex flex-wrap items-center gap-x-4 gap-y-1">
              <StatusBadge tone={connected ? 'success' : state.approval ? 'warning' : 'neutral'}>
                {t(
                  connected
                    ? 'connected'
                    : state.approval
                      ? 'approval'
                      : state.removal === 'unconfirmed'
                        ? 'removal.unconfirmed'
                        : 'waiting'
                )}
              </StatusBadge>
              {connected && (
                <span className="text-fg-muted text-xs">
                  {[system && systems[system], state.version && t('version', state)]
                    .filter(Boolean)
                    .join(' · ')}
                </span>
              )}
            </div>
            {!connected && (
              <p className="text-fg-muted m-0 text-xs">
                {t(
                  state.approval
                    ? 'approvalHint'
                    : state.removal === 'unconfirmed'
                      ? 'removal.unconfirmedHint'
                      : 'waitingHint'
                )}
              </p>
            )}
            {connected && !state.ours && (
              <p className="text-fg-muted m-0 text-xs">{t('otherProgram')}</p>
            )}
            {connected &&
              state.ours &&
              setup?.agentVersion &&
              newerVersion(setup.agentVersion, state.version) && (
                <Alert
                  type="warning"
                  showIcon
                  title={t('update', { version: setup.agentVersion })}
                />
              )}
            <div className="flex flex-wrap items-baseline gap-x-3 gap-y-1">
              <span className="text-fg-muted text-xs">{t('fingerprint')}</span>
              <code className="text-fg break-all">{state.fingerprint}</code>
            </div>
            {connected && state.removable && (
              <div className="flex flex-wrap items-center gap-x-4 gap-y-2">
                <Button
                  size="small"
                  danger
                  loading={state.removal === 'started'}
                  onClick={() => void removeAgent()}
                >
                  {t('removal.button')}
                </Button>
                {state.removal && (
                  <span role="status" className="text-fg-muted text-xs">
                    {t(
                      `removal.${state.removal === 'asked' && system !== 'windows' ? 'started' : state.removal}`
                    )}
                  </span>
                )}
              </div>
            )}
          </Panel>
        </SettingsSection>
      )}
      <SettingsSection title={t('program')} description={t('programHint')}>
        <dl className="m-0 space-y-2 text-sm">
          <div>
            <dt className="font-medium">Windows</dt>
            <dd className="text-fg-muted m-0">{t('windowsHint')}</dd>
          </div>
          <div>
            <dt className="font-medium">Linux</dt>
            <dd className="text-fg-muted m-0">{t('linuxHint')}</dd>
          </div>
          {setup?.macosAgent?.available && (
            <div>
              <dt className="font-medium">macOS</dt>
              <dd className="text-fg-muted m-0">{t('macosHint')}</dd>
            </div>
          )}
        </dl>
        {setup && disk && (
          <Panel className="flex flex-wrap items-center gap-x-4 gap-y-2">
            <StatusBadge tone={disk.attached ? (disk.stale ? 'warning' : 'success') : 'neutral'}>
              {t(disk.attached ? (disk.stale ? 'diskStale' : 'diskAttached') : 'diskMissing')}
            </StatusBadge>
            {!onDisk && disk.wanted && (
              <Popconfirm title={t('reconnectConfirm')} onConfirm={() => void reconnectUsb()}>
                <Button size="small" loading={reconnecting}>
                  {t('reconnect')}
                </Button>
              </Popconfirm>
            )}
            {!onDisk &&
              (
                [
                  ['Windows', setup.agent],
                  ['Linux', setup.linuxAgent],
                  ['macOS', setup.macosAgent]
                ] as const
              ).map(
                ([name, file]) =>
                  file?.available && (
                    <a
                      key={name}
                      href={file.path}
                      download
                      className="text-info inline-flex items-center gap-1.5 text-sm"
                    >
                      <DownloadIcon size={16} aria-hidden />
                      {t('download')} ({name})
                    </a>
                  )
              )}
          </Panel>
        )}
      </SettingsSection>
      <SettingsSection title={t('allowed')}>
        {switches.map((name) => (
          <SettingRow
            key={name}
            label={t(`${name}.title`)}
            description={t(`${name}.description`)}
            htmlFor={`computer-agent-${name}`}
          >
            <Switch
              id={`computer-agent-${name}`}
              aria-describedby={`computer-agent-${name}-description`}
              checked={state?.settings[name] ?? false}
              loading={saving === name}
              disabled={!state || saving !== undefined}
              onChange={(on) => void change(name, on)}
            />
          </SettingRow>
        ))}
      </SettingsSection>
      <HostSensorsSections settings={sensors} agentHint={sensorsHint} />
    </div>
  );
};
