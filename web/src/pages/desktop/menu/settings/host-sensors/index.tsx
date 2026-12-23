import { useState } from 'react';
import { Alert, Button, Checkbox, InputNumber, Select } from 'antd';
import clsx from 'clsx';
import { StarIcon } from 'lucide-react';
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
  type HostSensor
} from '@/lib/host-sensors.ts';
import { HostSystemLines } from '@/components/host-system.tsx';
import { Panel, SettingRow, SettingsSection, StatusBadge } from '@/components/ui/settings.tsx';

import type { HostSensorsMode, HostSensorsSettings, WatchdogAction } from './state.ts';

// The part of Computer > NanoKVM OS Agent about the computer's sensors: how the
// reports arrive, the watchdog, and the last report with the readings chosen
// to be shown. agentHint says why the agent sends none.
export const HostSensorsSections = ({
  settings: { state, saving, failed, lost, save },
  agentHint
}: {
  settings: HostSensorsSettings;
  agentHint?: string;
}) => {
  const { t } = useTranslation('translation', { keyPrefix: 'settings.hostSensors' });
  // While choosing: every reading of the report by key, shown or not, and
  // the keys of the readings starred for the overview, in the order chosen.
  const [draft, setDraft] = useState<Record<string, boolean>>();
  const [stars, setStars] = useState<string[]>([]);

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
            : state.mode === 'agent' && agentHint
              ? agentHint
              : state.mode === 'network' && state.network.addresses.length === 0
                ? t('networkUnavailable')
                : t('waiting');

  return (
    <>
      {failed && <Alert type="error" showIcon message={t('saveFailed')} />}
      <SettingsSection title={t('title')} description={t('about')}>
        <SettingRow
          label={t('modeLabel')}
          htmlFor="host-sensors-mode"
          description={
            state?.mode === 'serial' ? t('serialNote', { port: state.serial.port }) : undefined
          }
        >
          <Select<HostSensorsMode>
            id="host-sensors-mode"
            className="min-w-40"
            aria-describedby="host-sensors-mode-description"
            value={state?.mode}
            loading={saving || !state}
            disabled={saving || !state}
            onChange={(mode) => void save('', { mode })}
            options={(['off', 'agent', 'serial', 'network'] as const).map((mode) => ({
              value: mode,
              label: t(`mode.${mode}`)
            }))}
          />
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
            {agent &&
              state.mode !== 'agent' &&
              state.agentVersion &&
              newerVersion(state.agentVersion, agent.version) && (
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
    </>
  );
};
