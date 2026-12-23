import { useEffect, useState } from 'react';
import { Alert, Button, Checkbox, InputNumber, Select } from 'antd';
import clsx from 'clsx';
import { DownloadIcon, StarIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import {
  agentInfo,
  groupSensors,
  isShown,
  maxPinned,
  newerVersion,
  sensorHardwareLabel,
  sensorKey,
  sensorValue,
  viewOverrides,
  type HostReport,
  type HostSensor
} from '@/lib/host-sensors.ts';
import { http } from '@/lib/http';
import { pollWhileVisible } from '@/lib/visible-poll.ts';
import { HostSystemLines } from '@/components/host-system.tsx';
import { Panel, SettingRow, SettingsSection, StatusBadge } from '@/components/ui/settings.tsx';

type Mode = 'off' | 'serial' | 'network';
type WatchdogAction = 'off' | 'notify' | 'reset' | 'cycle';
type State = {
  mode: Mode;
  serial: { port: string; state: string };
  network: { interface: string; addresses: string[]; path: string };
  agent: { path: string; available: boolean; size: number };
  linuxAgent?: { path: string; available: boolean; size: number };
  // The host watchdog: what to do after how long a silence of the agent;
  // armed once a report came; last is its last decision (a message key).
  watchdog?: { action: WatchdogAction; minutes: number; armed: boolean; last: string };
  // The agent version the package brings; '' when unknown.
  agentVersion: string;
  status: {
    report: HostReport | null;
    transport: string;
    age: number;
    stale: boolean;
  };
  // Which readings are shown: the exceptions to the default (lib/host-sensors),
  // and the readings of the overview's card (none: the overview's own choice).
  view: { overrides: Record<string, boolean>; pinned?: string[] };
  // The helper disk with the agent, as the computer sees it.
  disk: { attached: boolean; stale: boolean; wanted: boolean };
};

const url = '/api/vm/host-sensors';

// Computer > Computer sensors, the page of the package nanokvm-host-sensors:
// how the reports of the computer's nanokvm-sensors agent arrive, the agent
// itself, and the last report with the readings chosen to be shown.
export const HostSensorsPage = () => {
  const { t } = useTranslation('translation', { keyPrefix: 'settings.hostSensors' });
  const [state, setState] = useState<State>();
  const [saving, setSaving] = useState(false);
  const [failed, setFailed] = useState(false);
  // The last poll got no answer: the readings kept on the page are old.
  const [lost, setLost] = useState(false);
  // While choosing: every reading of the report by key, shown or not, and
  // the keys of the readings starred for the overview, in the order chosen.
  const [draft, setDraft] = useState<Record<string, boolean>>();
  const [stars, setStars] = useState<string[]>([]);

  useEffect(() => {
    let disposed = false;
    const poll = async () => {
      try {
        const rsp = await http.request<State>({ method: 'get', url, timeout: 8000 });
        if (disposed) return;
        if (rsp.code === 0) setState(rsp.data);
        setLost(rsp.code !== 0);
      } catch {
        // The last state stays on the page, marked as not fresh: its age
        // and freshness are the server's and no longer advance.
        if (!disposed) setLost(true);
      }
    };
    void poll();
    const stop = pollWhileVisible(() => void poll(), 3000);
    return () => {
      disposed = true;
      stop();
    };
  }, []);

  const save = async (path: string, data: unknown) => {
    setSaving(true);
    setFailed(false);
    try {
      const rsp = await http.request<State>({ method: 'put', url: url + path, data });
      if (rsp.code !== 0) throw new Error(rsp.msg);
      setState(rsp.data);
      return true;
    } catch {
      setFailed(true);
      return false;
    } finally {
      setSaving(false);
    }
  };

  const report = state?.status.report;
  const agent = report ? agentInfo(report.agent) : undefined;
  const overrides = state?.view?.overrides ?? {};
  const shownNow = (sensor: HostSensor) =>
    draft ? (draft[sensorKey(sensor)] ?? false) : isShown(sensor, overrides);
  // While choosing, every reading is listed; otherwise the chosen ones.
  const groups = groupSensors(report?.sensors.filter((s) => draft || shownNow(s)) ?? []);
  const pinned = state?.view?.pinned ?? [];
  const startChoosing = () => {
    setStars(pinned);
    setDraft(
      Object.fromEntries((report?.sensors ?? []).map((s) => [sensorKey(s), isShown(s, overrides)]))
    );
  };
  const saveChoice = async () => {
    if (!draft || !report) return;
    if (
      await save('/view', {
        overrides: viewOverrides(report.sensors, draft, overrides),
        pinned: stars
      })
    )
      setDraft(undefined);
  };
  const toggleStar = (key: string) =>
    setStars(stars.includes(key) ? stars.filter((k) => k !== key) : [...stars, key]);
  const hint = !state
    ? ''
    : state.mode === 'off'
      ? t('offHint')
      : state.mode === 'serial' && state.serial.state === 'unavailable'
        ? t('serialUnavailable')
        : state.mode === 'serial' && state.serial.state === 'busy'
          ? t('serialBusy')
          : state.mode === 'serial' && state.serial.state === 'console'
            ? t('serialConsole')
            : state.mode === 'network' && state.network.addresses.length === 0
              ? t('networkUnavailable')
              : t('waiting');

  return (
    <div className="space-y-6">
      <p className="text-fg-muted m-0 text-sm">{t('about')}</p>
      {failed && <Alert type="error" showIcon message={t('saveFailed')} />}
      <SettingsSection title={t('connection')}>
        <SettingRow
          label={t('modeLabel')}
          htmlFor="host-sensors-mode"
          description={
            state?.mode === 'serial' ? t('serialNote', { port: state.serial.port }) : undefined
          }
        >
          <Select<Mode>
            id="host-sensors-mode"
            className="min-w-40"
            aria-describedby="host-sensors-mode-description"
            value={state?.mode}
            loading={saving || !state}
            disabled={saving || !state}
            onChange={(mode) => void save('', { mode })}
            options={(['off', 'serial', 'network'] as const).map((mode) => ({
              value: mode,
              label: t(`mode.${mode}`)
            }))}
          />
        </SettingRow>
        <SettingRow label={t('agent')} description={t('agentHint')} stacked>
          {state && (
            <div className="flex flex-wrap items-center gap-x-4 gap-y-2">
              <StatusBadge
                tone={state.disk.attached ? (state.disk.stale ? 'warning' : 'success') : 'neutral'}
              >
                {t(
                  state.disk.attached
                    ? state.disk.stale
                      ? 'diskStale'
                      : 'diskAttached'
                    : 'diskMissing'
                )}
              </StatusBadge>
              {state.agent.available && !(state.disk.attached && !state.disk.stale) && (
                <a
                  href={state.agent.path}
                  download
                  className="text-info inline-flex items-center gap-1.5 text-sm"
                >
                  <DownloadIcon size={16} aria-hidden />
                  {t('download')} (Windows)
                </a>
              )}
              {state.linuxAgent?.available && !(state.disk.attached && !state.disk.stale) && (
                <a
                  href={state.linuxAgent.path}
                  download
                  className="text-info inline-flex items-center gap-1.5 text-sm"
                >
                  <DownloadIcon size={16} aria-hidden />
                  {t('download')} (Linux)
                </a>
              )}
            </div>
          )}
        </SettingRow>
      </SettingsSection>
      {state?.watchdog && (
        <SettingsSection title={t('watchdog')}>
          <SettingRow
            label={t('watchdogAction')}
            htmlFor="host-watchdog-action"
            description={state.mode === 'network' ? t('watchdogHint') : t('watchdogNetworkOnly')}
            stacked
          >
            <div className="flex flex-wrap items-center gap-2">
              <Select<WatchdogAction>
                id="host-watchdog-action"
                className="min-w-56"
                value={state.watchdog.action}
                disabled={saving || state.mode !== 'network'}
                onChange={(action) =>
                  void save('/watchdog', { action, minutes: state.watchdog?.minutes ?? 5 })
                }
                options={(['off', 'notify', 'reset', 'cycle'] as const).map((value) => ({
                  value,
                  label: t(`watchdogActions.${value}`)
                }))}
              />
              <InputNumber
                aria-label={t('watchdogMinutes')}
                min={2}
                max={60}
                value={state.watchdog.minutes}
                disabled={saving || state.mode !== 'network'}
                addonAfter={t('watchdogMinutes')}
                onChange={(minutes) => {
                  if (minutes && minutes !== state.watchdog?.minutes)
                    void save('/watchdog', { action: state.watchdog?.action ?? 'off', minutes });
                }}
              />
              {state.watchdog.action !== 'off' && state.mode === 'network' && (
                <StatusBadge tone={state.watchdog.armed ? 'success' : 'neutral'}>
                  {t(state.watchdog.armed ? 'watchdogArmed' : 'watchdogWaiting')}
                </StatusBadge>
              )}
            </div>
          </SettingRow>
        </SettingsSection>
      )}
      <SettingsSection
        title={t('readings')}
        actions={
          report &&
          (draft ? (
            <>
              <Button size="small" onClick={() => setDraft(undefined)} disabled={saving}>
                {t('cancel')}
              </Button>
              <Button
                size="small"
                type="primary"
                loading={saving}
                onClick={() => void saveChoice()}
              >
                {t('save')}
              </Button>
            </>
          ) : (
            <Button size="small" onClick={startChoosing}>
              {t('choose')}
            </Button>
          ))
        }
      >
        {!report && <p className="text-fg-muted m-0 text-sm">{hint}</p>}
        {report && state && (
          <Panel className="min-w-0">
            <div className="text-fg-muted mb-3 flex flex-wrap items-center gap-x-3 gap-y-1 text-xs">
              <span className="text-fg wrap-break-word">
                {[report.host, report.os].filter(Boolean).join(' · ')}
              </span>
              <span>{t(`mode.${state.status.transport}`)}</span>
              {agent && (
                <span>
                  {t('agentVersion', { version: agent.version })}
                  {agent.system ? ` (${agent.system})` : ''}
                </span>
              )}
              <StatusBadge tone={state.status.stale || lost ? 'danger' : 'success'}>
                {state.status.stale || lost
                  ? t('stale')
                  : t('age', { seconds: Math.round(state.status.age / 1000) })}
              </StatusBadge>
            </div>
            {agent && state.agentVersion && newerVersion(state.agentVersion, agent.version) && (
              <Alert
                className="mb-3"
                type="warning"
                showIcon
                message={t('agentUpdate', { version: state.agentVersion })}
              />
            )}
            {report.limited && (
              <Alert className="mb-3" type="info" showIcon message={t('limited')} />
            )}
            {report.system && (
              <dl className="border-line mt-0 mb-4 border-b pb-2">
                <HostSystemLines system={report.system} fresh={!state.status.stale && !lost} />
              </dl>
            )}
            {draft && (
              <div className="text-fg-muted mb-3 flex flex-wrap items-center gap-2 text-xs">
                {t('starHint', { count: maxPinned })}
                <Button
                  size="small"
                  disabled={saving || stars.length === 0}
                  onClick={() => setStars([])}
                >
                  {t('resetStars')}
                </Button>
              </div>
            )}
            {groups.length === 0 && <p className="text-fg-muted m-0 text-sm">{t('noneShown')}</p>}
            <div className="grid gap-x-6 gap-y-4 md:grid-cols-2">
              {groups.map((group) => {
                const on = group.sensors.filter(shownNow).length;
                const label =
                  sensorHardwareLabel(group.hardware, report.host) || (draft ? t('readings') : '');
                return (
                  <div key={`${group.type}/${group.hardware}`} className="min-w-0 text-sm">
                    {label && (
                      <div className="mb-1 flex items-center gap-2 font-medium wrap-break-word">
                        {draft && (
                          <Checkbox
                            aria-label={label}
                            checked={on === group.sensors.length}
                            indeterminate={on > 0 && on < group.sensors.length}
                            onChange={(event) =>
                              setDraft({
                                ...draft,
                                ...Object.fromEntries(
                                  group.sensors.map((s) => [sensorKey(s), event.target.checked])
                                )
                              })
                            }
                          />
                        )}
                        <span className="min-w-0">{label}</span>
                      </div>
                    )}
                    <dl className="m-0">
                      {group.sensors.map((sensor, index) => (
                        <div
                          key={`${sensor.kind}/${sensor.name}/${index}`}
                          className="flex justify-between gap-3 py-0.5"
                        >
                          <dt className="text-fg-muted flex min-w-0 items-start gap-2 wrap-break-word">
                            {draft && (
                              <Checkbox
                                aria-label={sensor.name}
                                checked={shownNow(sensor)}
                                onChange={(event) =>
                                  setDraft({ ...draft, [sensorKey(sensor)]: event.target.checked })
                                }
                              />
                            )}
                            <span className="min-w-0">{sensor.name}</span>
                          </dt>
                          <dd className="text-fg m-0 flex shrink-0 items-start gap-2 tabular-nums">
                            {sensorValue(sensor)}
                            {draft ? (
                              <button
                                type="button"
                                role="switch"
                                aria-checked={stars.includes(sensorKey(sensor))}
                                aria-label={t('star', { name: sensor.name })}
                                title={t('star', { name: sensor.name })}
                                disabled={
                                  !stars.includes(sensorKey(sensor)) && stars.length >= maxPinned
                                }
                                onClick={() => toggleStar(sensorKey(sensor))}
                                className={clsx(
                                  'nanokvm-button-base flex size-5 items-center justify-center rounded disabled:opacity-40',
                                  stars.includes(sensorKey(sensor))
                                    ? 'text-warning'
                                    : 'text-fg-muted hover:text-fg'
                                )}
                              >
                                <StarIcon
                                  size={15}
                                  fill={stars.includes(sensorKey(sensor)) ? 'currentColor' : 'none'}
                                  aria-hidden
                                />
                              </button>
                            ) : (
                              pinned.includes(sensorKey(sensor)) && (
                                <StarIcon
                                  size={13}
                                  fill="currentColor"
                                  className="text-warning mt-0.5"
                                  role="img"
                                  aria-label={t('starred')}
                                />
                              )
                            )}
                          </dd>
                        </div>
                      ))}
                    </dl>
                  </div>
                );
              })}
            </div>
          </Panel>
        )}
      </SettingsSection>
    </div>
  );
};
