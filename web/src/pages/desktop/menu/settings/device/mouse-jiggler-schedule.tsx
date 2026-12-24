import { useState } from 'react';
import { Checkbox, Select, Switch } from 'antd';
import { useTranslation } from 'react-i18next';

import { setMouseJigglerSchedule, type JigglerSchedule } from '@/api/vm.ts';
import { showRequestError } from '@/lib/show-request-error.ts';
import { TimeOfDay } from '@/components/time-of-day.tsx';
import { SettingRow } from '@/components/ui/settings.tsx';

import { weekdayName } from '../schedule/when.ts';

const intervals = [5, 15, 30, 60, 120, 300, 600, 900, 1800, 3600];

const pad = (value: number) => String(value).padStart(2, '0');

type MouseJigglerScheduleProps = {
  schedule: JigglerSchedule;
  onSaved: (schedule: JigglerSchedule) => void;
};

// How long the jiggler waits, and the hours it works in. Every change is
// saved at once.
export const MouseJigglerSchedule = ({ schedule, onSaved }: MouseJigglerScheduleProps) => {
  const { t, i18n } = useTranslation();
  const [saving, setSaving] = useState(false);

  async function save(change: Partial<JigglerSchedule>) {
    if (saving) return;
    const next = { ...schedule, ...change };
    setSaving(true);
    try {
      const rsp = await setMouseJigglerSchedule(next);
      if (rsp.code !== 0) showRequestError(rsp);
      else onSaved(next);
    } catch (error) {
      showRequestError(error);
    } finally {
      setSaving(false);
    }
  }

  const time = (key: 'from' | 'to') => {
    const [hour, minute] = schedule[key].split(':').map(Number);
    return (
      <div className="flex items-center gap-2">
        <span className="text-fg-muted text-xs">{t(`settings.device.mouseJiggler.${key}`)}</span>
        <TimeOfDay
          hour={hour}
          minute={minute}
          disabled={saving}
          hourLabel={`${t(`settings.device.mouseJiggler.${key}`)}, ${t('settings.schedule.time')}`}
          minuteLabel={`${t(`settings.device.mouseJiggler.${key}`)}, ${t('settings.schedule.minuteOfHour')}`}
          onChange={(h, m) => void save({ [key]: `${pad(h)}:${pad(m)}` })}
        />
      </div>
    );
  };

  // An interval set through the API stays in the list.
  const seconds = [...new Set([...intervals, schedule.interval])].sort((a, b) => a - b);
  return (
    <>
      <SettingRow
        label={t('settings.device.mouseJiggler.interval')}
        description={t('settings.device.mouseJiggler.intervalDescription')}
        htmlFor="mouse-jiggler-interval"
      >
        <Select
          id="mouse-jiggler-interval"
          aria-describedby="mouse-jiggler-interval-description"
          style={{ width: 180 }}
          value={schedule.interval}
          disabled={saving}
          onChange={(interval: number) => void save({ interval })}
          options={seconds.map((value) => ({
            value,
            label:
              value % 60
                ? t('settings.device.mouseJiggler.seconds', { count: value })
                : t('settings.device.mouseJiggler.minutes', { count: value / 60 })
          }))}
        />
      </SettingRow>
      <SettingRow
        label={t('settings.device.mouseJiggler.limited')}
        description={t('settings.device.mouseJiggler.limitedDescription')}
        htmlFor="mouse-jiggler-limited"
      >
        <Switch
          id="mouse-jiggler-limited"
          aria-describedby="mouse-jiggler-limited-description"
          checked={schedule.limited}
          loading={saving}
          onChange={(limited) => void save({ limited })}
        />
      </SettingRow>
      {schedule.limited && (
        <div className="space-y-3">
          <Checkbox.Group
            aria-label={t('settings.device.mouseJiggler.days')}
            value={schedule.days}
            onChange={(days) => {
              // The last day stays: a schedule without days would never run.
              if (days.length > 0) void save({ days });
            }}
            options={[1, 2, 3, 4, 5, 6, 0].map((day) => ({
              value: day,
              label: weekdayName(day, i18n.language)
            }))}
          />
          <div className="flex flex-wrap gap-x-6 gap-y-2">
            {time('from')}
            {time('to')}
          </div>
          {schedule.to <= schedule.from && (
            <div className="text-fg-muted text-xs">{t('settings.device.mouseJiggler.nextDay')}</div>
          )}
        </div>
      )}
    </>
  );
};
