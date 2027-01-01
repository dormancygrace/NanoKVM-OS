import { useEffect, useState, type ReactNode } from 'react';
import { useAuth } from '@/contexts/auth.ts';
import clsx from 'clsx';
import { useAtomValue } from 'jotai';
import { DiscIcon, LogsIcon, ScrollTextIcon, SquareTerminalIcon, WebcamIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';
import { Link } from 'react-router-dom';

import { subscribeLiveStatus } from '@/lib/live-status.ts';
import { atxEnabledAtom, atxLedsAtom, atxLocalChange } from '@/jotai/atx.ts';
import { hostReports, useHostSensors } from '@/hooks/useHostSensors.ts';
import { HostSystemLines } from '@/components/host-system.tsx';
import { Robot } from '@/components/icons/robot.tsx';
import { Panel, StatusBadge } from '@/components/ui/settings.tsx';
import { Power } from '@/pages/desktop/menu/power';

import { cameFrom, settingsPath, wayOf } from './paths.ts';

// A viewer is not given what the computer's agent reports.
const useMayReadHost = () => useAuth().account.role !== 'viewer';

// Whether the computer is on: what its power LED says, and where the LED says
// nothing (it is not connected) a computer whose agent reports is on.
function usePowerOn(): boolean | null {
  // undefined: the device has not answered yet
  const [led, setLed] = useState<boolean | null>();
  const mayRead = useMayReadHost();
  const reports = hostReports(useHostSensors(led === null && mayRead));
  useEffect(
    () =>
      subscribeLiveStatus((live, startedAt) => {
        if (startedAt >= atxLocalChange.at) setLed(live?.powerOn ?? null);
      }),
    []
  );
  return led ?? (reports ? true : null);
}

function HostPowerStatus({ header = false }: { header?: boolean }) {
  const { t } = useTranslation();
  const powerOn = usePowerOn();
  const status = powerOn === null ? 'unknown' : powerOn ? 'poweredOn' : 'poweredOff';
  const label = t(`overview.host.${status}`);
  if (!header) return label;
  return (
    <span className="text-fg-muted flex items-center gap-2 text-sm whitespace-nowrap">
      {powerOn !== null && (
        <span
          aria-hidden="true"
          className={clsx(
            'size-2 shrink-0 rounded-full',
            powerOn ? 'bg-success' : 'bg-neutral-500'
          )}
        />
      )}
      {t('settings.keyboardLedStatus.indicatorLabel', {
        label: t('overview.host.powerStatus'),
        state: label
      })}
    </span>
  );
}

export const HostState = () => {
  const leds = useAtomValue(atxLedsAtom);
  return leds ? <HostPowerStatus header /> : null;
};

const Line = ({ label, children }: { label: string; children: ReactNode }) => (
  <div className="border-line flex break-inside-avoid justify-between gap-3 border-t py-1.5 text-sm first:border-t-0">
    <dt className="text-fg-muted">{label}</dt>
    <dd className="m-0 min-w-0 text-right break-all">{children}</dd>
  </div>
);

// The host: its power status, from its LEDs over ATX, and what it is, while
// its sensors agent reports: its name and system first, then its model,
// firmware, processor, memory, addresses. Without both there is nothing to
// show, and no panel. The description stays when the agent goes silent (a
// computer that is off is still that computer), marked as not fresh.
export const HostCard = ({ log, className }: { log: boolean; className?: string }) => {
  const { t } = useTranslation();
  const leds = useAtomValue(atxLedsAtom);
  const view = useHostSensors(useMayReadHost());
  const { state } = view;
  const report = state && state.mode !== 'off' ? state.status.report : null;
  if (!leds && !report) return null;
  const fresh = hostReports(view);

  return (
    <Panel className={clsx('@container flex flex-col gap-3', className)}>
      <div className="flex items-center justify-between gap-3">
        <span className="text-fg text-sm font-medium">{t('overview.host.title')}</span>
        {report && !fresh && (
          <StatusBadge tone="danger">{t('settings.hostSensors.stale')}</StatusBadge>
        )}
      </div>
      {report && (report.host || report.os) && (
        <div className="min-w-0">
          <div className="text-fg-strong text-lg leading-tight font-semibold wrap-break-word">
            {report.host}
          </div>
          <div className="text-fg-muted text-sm wrap-break-word">{report.os}</div>
        </div>
      )}
      {/* A wide card has its lines in two columns, each under a rule: half
          the height, beside readings that take two rows. */}
      <dl className="m-0 @[500px]:columns-2 @[500px]:gap-x-8 @[500px]:[&>div:first-child]:border-t">
        {leds && (
          <Line label={t('overview.host.powerStatus')}>
            <HostPowerStatus />
          </Line>
        )}
        {report && <HostSystemLines system={report.system} fresh={fresh} />}
      </dl>
      {log && (
        <Link to="/computer-log" className="flex items-center gap-2 text-sm">
          <LogsIcon size={16} />
          {t('computerLog.title')}
        </Link>
      )}
    </Panel>
  );
};

const tile = 'border-line bg-surface text-fg min-h-13 rounded-xl border px-3.5 hover:bg-tint/10';

// What is done to the host without its screen, as buttons with their names:
// where there is no navigation beside the page to hold them. Each is there
// with what it needs (the host's buttons over ATX, an administrator).
export const HostActions = ({
  admin,
  locked,
  camera,
  log
}: {
  admin: boolean;
  locked: boolean;
  camera: boolean;
  log: boolean;
}) => {
  const { t } = useTranslation();
  const atx = useAtomValue(atxEnabledAtom) === true;
  const canOperate = useAuth().account.role !== 'viewer';
  const way = wayOf(locked);
  return (
    <div className="grid w-full grid-cols-2 gap-2">
      {atx && canOperate && <Power label className={tile} placement="bottomLeft" />}
      {admin && (
        <Link
          to="/media"
          {...way.props}
          className={clsx('flex items-center gap-3 text-sm no-underline', tile, way.className)}
        >
          <DiscIcon size={18} />
          <span className="truncate">{t('media.title')}</span>
        </Link>
      )}
      {admin && (
        <Link
          to="/terminal"
          {...way.props}
          className={clsx('flex items-center gap-3 text-sm no-underline', tile, way.className)}
        >
          <SquareTerminalIcon size={18} />
          <span className="truncate">{t('terminal.title')}</span>
        </Link>
      )}
      {admin && (
        <Link
          to="/agent"
          {...way.props}
          className={clsx('flex items-center gap-3 text-sm no-underline', tile, way.className)}
        >
          <Robot size={18} />
          <span className="truncate">{t('picoclaw.title')}</span>
        </Link>
      )}
      {log && (
        <Link
          to="/computer-log"
          {...way.props}
          className={clsx('flex items-center gap-3 text-sm no-underline', tile, way.className)}
        >
          <LogsIcon size={18} />
          <span className="truncate">{t('computerLog.title')}</span>
        </Link>
      )}
      {camera && (
        <Link
          to={settingsPath('camera')}
          state={cameFrom('/overview')}
          {...way.props}
          className={clsx('flex items-center gap-3 text-sm no-underline', tile, way.className)}
        >
          <WebcamIcon size={18} />
          <span className="truncate">{t('camera.title')}</span>
        </Link>
      )}
      {admin && (
        <Link
          to={settingsPath('system-events')}
          state={cameFrom('/overview')}
          {...way.props}
          className={clsx('flex items-center gap-3 text-sm no-underline', tile, way.className)}
        >
          <ScrollTextIcon size={18} />
          <span className="truncate">{t('settings.events.title')}</span>
        </Link>
      )}
    </div>
  );
};
