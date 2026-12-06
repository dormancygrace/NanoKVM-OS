import { useEffect, useState, type ReactNode } from 'react';
import { Switch } from 'antd';
import clsx from 'clsx';
import { useAtomValue } from 'jotai';
import { ScrollTextIcon, WebcamIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';
import { Link } from 'react-router-dom';

import { changeCapture } from '@/lib/capture-control.ts';
import { subscribeLiveStatus } from '@/lib/live-status.ts';
import { atxEnabledAtom, atxLocalChange } from '@/jotai/atx.ts';
import { captureBusyAtom, captureReadyAtom, isHdmiEnabledAtom } from '@/jotai/screen.ts';
import { useCameraPresent } from '@/hooks/useCameraPresent.ts';
import { useVirtualDisk } from '@/hooks/useVirtualDisk.ts';
import { Robot } from '@/components/icons/robot.tsx';
import { Panel } from '@/components/ui/settings.tsx';
import { DownloadImage } from '@/pages/desktop/menu/download.tsx';
import { Image } from '@/pages/desktop/menu/image';
import { Power } from '@/pages/desktop/menu/power';
import { Terminal } from '@/pages/desktop/menu/terminal';

import { cameFrom, settingsPath, wayOf } from './paths.ts';

function HostPowerStatus({ header = false }: { header?: boolean }) {
  const { t } = useTranslation();
  const [powerOn, setPowerOn] = useState<boolean | null>(null);
  useEffect(
    () =>
      subscribeLiveStatus((live, startedAt) => {
        if (startedAt >= atxLocalChange.at) setPowerOn(live?.powerOn ?? null);
      }),
    []
  );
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
  const atx = useAtomValue(atxEnabledAtom);
  return atx ? <HostPowerStatus header /> : null;
};

// The capture switch with its name beside it.
export const CaptureSwitch = ({ className }: { className?: string }) => {
  const { t } = useTranslation();
  const enabled = useAtomValue(isHdmiEnabledAtom);
  const ready = useAtomValue(captureReadyAtom);
  const busy = useAtomValue(captureBusyAtom);
  const [error, setError] = useState(false);
  return (
    <label className={clsx('flex cursor-pointer items-center gap-2 text-sm', className)}>
      <span className={error ? 'text-danger' : undefined}>
        {t(error ? 'capture.failed' : 'dashboard.capture')}
      </span>
      <Switch
        size="small"
        checked={enabled}
        loading={busy}
        disabled={!ready}
        onChange={(next) => {
          setError(false);
          void changeCapture(next).catch(() => setError(true));
        }}
      />
    </label>
  );
};

const Line = ({ label, children }: { label: string; children: ReactNode }) => (
  <div className="border-line flex justify-between gap-3 border-t py-1.5 text-sm first:border-t-0">
    <dt className="text-fg-muted">{label}</dt>
    <dd className="m-0 min-w-0 text-right break-all">{children}</dd>
  </div>
);

// The power status of the host, with ATX power control. Without it there is
// nothing to show, and no panel.
export const HostCard = ({ className }: { className?: string }) => {
  const { t } = useTranslation();
  const atx = useAtomValue(atxEnabledAtom);
  if (!atx) return null;

  return (
    <Panel className={clsx('flex flex-col gap-3', className)}>
      <span className="text-fg text-sm font-medium">{t('overview.host.title')}</span>
      <dl className="m-0">
        <Line label={t('overview.host.powerStatus')}>
          <HostPowerStatus />
        </Line>
      </dl>
    </Panel>
  );
};

const tile =
  'border-line bg-surface text-fg min-h-13 rounded-xl border px-3.5 hover:bg-neutral-700/50';

// What is done to the host without its screen, as buttons with their names:
// where there is no navigation beside the page to hold them. Each is there
// with what it needs (ATX power control, the virtual disk, an administrator).
export const HostActions = ({ admin, locked }: { admin: boolean; locked: boolean }) => {
  const { t } = useTranslation();
  const atx = useAtomValue(atxEnabledAtom) === true;
  const disk = useVirtualDisk() === true;
  const camera = useCameraPresent();
  const way = wayOf(locked);
  // A popover opens along the outer edge of its tile (the grid has two columns), so on a phone it keeps the page's
  // margin instead of running to the screen edge. The disk tile shows only with the virtual disk.
  const side = (index: number) => (index % 2 === 0 ? 'bottomLeft' : 'bottomRight');
  const download = (atx ? 1 : 0) + (disk ? 1 : 0);
  return (
    <div className="grid w-full grid-cols-2 gap-2">
      {atx && <Power label className={tile} placement="bottomLeft" />}
      <Image label className={tile} />
      {admin && <DownloadImage label className={tile} placement={side(download)} />}
      {admin && <Terminal label className={tile} placement={side(download + 1)} />}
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
