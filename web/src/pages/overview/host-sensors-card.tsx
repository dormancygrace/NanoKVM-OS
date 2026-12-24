import { useLayoutEffect, useRef, useState } from 'react';
import { useAuth } from '@/contexts/auth.ts';
import clsx from 'clsx';
import { ThermometerIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import {
  pinnedSensors,
  sensorFill,
  sensorHardwareLabel,
  sensorKey,
  sensorParts,
  sensorTone,
  tileColumns,
  type HostSensor
} from '@/lib/host-sensors.ts';
import { hostReports, useHostSensors } from '@/hooks/useHostSensors.ts';
import { StatusBadge } from '@/components/ui/settings.tsx';

import { Card } from './scenarios.tsx';

const fillClass = { danger: 'bg-danger', warning: 'bg-warning' } as const;

// One reading: its name, its value, how full it is where that has a top,
// and the part it belongs to.
const Tile = ({ sensor, host }: { sensor: HostSensor; host: string }) => {
  const hardware = sensorHardwareLabel(sensor.hw, host);
  const { value, unit } = sensorParts(sensor);
  const fill = sensorFill(sensor);
  const tone = sensorTone(sensor);
  return (
    <div className="border-line min-w-0 rounded-lg border px-3 py-2">
      <dt className="text-fg-muted line-clamp-2 text-xs break-words" title={sensor.name}>
        {sensor.name}
      </dt>
      <dd className="m-0">
        <span
          className={clsx(
            'block truncate text-lg font-medium tabular-nums',
            tone === 'danger' ? 'text-danger' : tone === 'warning' && 'text-warning'
          )}
        >
          {value}
          {unit && <span className="text-fg-muted ml-1 text-xs font-normal">{unit}</span>}
        </span>
        <span
          aria-hidden
          className={clsx(
            'my-1 block h-1 overflow-hidden rounded-full',
            fill !== undefined && 'bg-line'
          )}
        >
          {fill !== undefined && (
            <span
              className={clsx('block h-full rounded-full', tone ? fillClass[tone] : 'bg-success')}
              style={{ width: `${fill}%` }}
            />
          )}
        </span>
        {hardware && (
          <span className="text-fg-muted line-clamp-3 text-[11px] break-words" title={hardware}>
            {hardware}
          </span>
        )}
      </dd>
    </div>
  );
};

// The tiles in even rows, as many a row as the card's width takes, all of one
// height: the tallest's. Old readings stay, dimmed: the last known state of a
// computer that went silent.
const Tiles = ({
  sensors,
  host,
  dimmed
}: {
  sensors: HostSensor[];
  host: string;
  dimmed: boolean;
}) => {
  const list = useRef<HTMLDListElement>(null);
  const [width, setWidth] = useState(0);
  useLayoutEffect(() => {
    const element = list.current;
    if (!element) return;
    const measure = () => setWidth(element.clientWidth);
    measure();
    const observer = new ResizeObserver(measure);
    observer.observe(element);
    return () => observer.disconnect();
  }, []);
  return (
    <dl
      ref={list}
      className={clsx('m-0 grid auto-rows-fr gap-2', dimmed && 'opacity-60')}
      style={{
        gridTemplateColumns: `repeat(${tileColumns(sensors.length, width)}, minmax(0, 1fr))`
      }}
    >
      {sensors.map((sensor) => (
        <Tile key={sensorKey(sensor)} sensor={sensor} host={host} />
      ))}
    </dl>
  );
};

// The computer's own readings on the overview: the ones chosen on the page of
// the computer sensors (its stars), or the main ones while none are chosen.
// There while the computer's agent has reported; an administrator gets to the
// page from here.
export const HostSensorsCard = ({
  admin,
  locked,
  className
}: {
  admin: boolean;
  locked: boolean;
  className?: string;
}) => {
  const { t } = useTranslation();
  const view = useHostSensors(useAuth().account.role !== 'viewer');
  const { state } = view;
  const report = state?.status.report;
  if (!state || state.mode === 'off' || !report) return null;
  const sensors = pinnedSensors(report.sensors, state.view.pinned);
  if (sensors.length === 0) return null;
  const fresh = hostReports(view);

  return (
    <Card
      icon={<ThermometerIcon size={18} />}
      title={t('settings.hostSensors.title')}
      badge={
        <StatusBadge tone={fresh ? 'success' : 'danger'}>
          {fresh
            ? t('settings.hostSensors.age', { seconds: Math.round(state.status.age / 1000) })
            : t('settings.hostSensors.stale')}
        </StatusBadge>
      }
      settings={admin ? 'services-host-sensors' : undefined}
      locked={locked}
      className={className}
    >
      <Tiles sensors={sensors} host={report.host} dimmed={!fresh} />
    </Card>
  );
};
