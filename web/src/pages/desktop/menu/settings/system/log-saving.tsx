import { useEffect, useState } from 'react';
import { Alert, InputNumber, Select, Switch } from 'antd';
import { useTranslation } from 'react-i18next';

import { getLogSaving, setLogSaving, type LogSaving, type LogSavingStatus } from '@/api/logs';
import { SettingRow, SettingsSection } from '@/components/ui/settings.tsx';

const sizes = [
  { value: 256, label: '256 KiB' },
  { value: 512, label: '512 KiB' },
  { value: 1024, label: '1 MiB' }
];

// The logs are in memory; here they can be saved to the device's storage as well.
export const LogSavingSettings = ({
  onChange
}: {
  onChange: (status: LogSavingStatus) => void;
}) => {
  const { t } = useTranslation('translation', { keyPrefix: 'settings.system.logs.saving' });
  const [status, setStatus] = useState<LogSavingStatus>();
  const [minutes, setMinutes] = useState<number | null>(null);
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState(false);

  const show = (value: LogSavingStatus) => {
    setStatus(value);
    setMinutes(value.minutes);
  };

  useEffect(() => {
    let disposed = false;
    getLogSaving()
      .then((response) => {
        if (disposed) return;
        if (response.code === 0) show(response.data);
        else setError(true);
      })
      .catch(() => {
        if (!disposed) setError(true);
      });
    return () => {
      disposed = true;
    };
  }, []);

  const save = async (change: Partial<LogSaving>) => {
    if (!status) return;
    const { enabled, by, minutes, kib } = { ...status, ...change };
    setBusy(true);
    setError(false);
    try {
      const response = await setLogSaving({ enabled, by, minutes, kib });
      if (response.code !== 0) throw new Error(response.msg);
      show(response.data);
      onChange(response.data);
    } catch {
      setMinutes(status.minutes);
      setError(true);
    } finally {
      setBusy(false);
    }
  };
  const saveMinutes = () => {
    // Enter disables the field while it saves, which is a blur as well.
    if (!status || busy || minutes === status.minutes) return;
    if (minutes === null) setMinutes(status.minutes);
    else void save({ minutes });
  };

  return (
    <SettingsSection>
      <SettingRow label={t('title')} description={t('hint')} htmlFor="log-saving">
        <Switch
          id="log-saving"
          aria-describedby="log-saving-description"
          checked={status?.enabled}
          disabled={!status}
          loading={busy}
          onChange={(enabled) => void save({ enabled })}
        />
      </SettingRow>
      {status?.enabled && (
        <SettingRow label={t('when')} description={t('whenHint')}>
          <div className="flex flex-wrap items-center gap-2">
            <Select
              style={{ minWidth: 150 }}
              aria-label={t('when')}
              value={status.by}
              disabled={busy}
              onChange={(by) => void save({ by })}
              options={(['minutes', 'size'] as const).map((value) => ({
                value,
                label: t(`by.${value}`)
              }))}
            />
            {status.by === 'minutes' ? (
              <InputNumber
                style={{ width: 120 }}
                aria-label={t('by.minutes')}
                min={1}
                max={60}
                precision={0}
                suffix={t('minutes')}
                value={minutes}
                disabled={busy}
                onChange={setMinutes}
                onBlur={saveMinutes}
                onPressEnter={saveMinutes}
              />
            ) : (
              <Select
                style={{ width: 120 }}
                aria-label={t('by.size')}
                value={status.kib}
                disabled={busy}
                onChange={(kib) => void save({ kib })}
                options={sizes}
              />
            )}
          </div>
        </SettingRow>
      )}
      {error && <Alert type="error" showIcon title={t('error')} />}
    </SettingsSection>
  );
};
