import { useState, type ReactNode } from 'react';
import { Button, message, Progress } from 'antd';
import clsx from 'clsx';
import { useAtomValue } from 'jotai';
import {
  BatteryChargingIcon,
  CastIcon,
  CopyIcon,
  PlusIcon,
  PowerIcon,
  SettingsIcon,
  XIcon
} from 'lucide-react';
import { useTranslation } from 'react-i18next';
import { Link } from 'react-router-dom';

import type { UpsStatus } from '@/api/extensions/netsvc.ts';
import type { RtspSettings } from '@/api/stream.ts';
import { writeClipboardText } from '@/lib/clipboard.ts';
import { upsBadges } from '@/lib/ups.ts';
import { atxEnabledAtom, atxLedsAtom } from '@/jotai/atx.ts';
import type { Scenarios } from '@/hooks/useScenarios.ts';
import { IconButton, Panel, StatusBadge } from '@/components/ui/settings.tsx';

import { cameFrom, settingsPath, wayOf } from './paths.ts';

export const Card = ({
  icon,
  title,
  badge,
  settings,
  locked,
  className,
  children
}: {
  icon: ReactNode;
  title: string;
  badge?: ReactNode;
  // the settings page behind the card, an administrator's
  settings?: string;
  locked: boolean;
  className?: string;
  children: ReactNode;
}) => {
  const { t } = useTranslation();
  const way = wayOf(locked);
  return (
    <Panel className={clsx('flex min-w-0 flex-col gap-3', className)}>
      <div className="flex items-center gap-2">
        <span className="text-fg-muted flex shrink-0">{icon}</span>
        <h3 className="text-fg m-0 min-w-0 flex-1 truncate text-sm font-medium">{title}</h3>
        {badge}
        {settings && (
          <Link
            to={settingsPath(settings)}
            state={cameFrom('/overview')}
            aria-label={t('dashboard.open', { name: title })}
            title={t('dashboard.open', { name: title })}
            {...way.props}
            className={clsx(
              'text-fg-muted hover:text-fg -my-1 flex size-7 items-center justify-center rounded-md',
              way.className
            )}
          >
            <SettingsIcon size={16} />
          </Link>
        )}
      </div>
      {children}
    </Panel>
  );
};

const Line = ({ label, children }: { label: string; children: ReactNode }) => (
  <div className="border-line flex justify-between gap-3 border-t py-1.5 text-sm first:border-t-0">
    <dt className="text-fg-muted">{label}</dt>
    <dd className="m-0 min-w-0 text-right wrap-break-word">{children}</dd>
  </div>
);

// The last answer stays when a request fails, and the card says so.
const Stale = () => {
  const { t } = useTranslation();
  return (
    <p role="status" className="text-fg-muted m-0 text-xs">
      {t('dashboard.stale')}
    </p>
  );
};

// The UPS the device reads: mains or battery first, then how long it lasts.
const UpsCard = ({
  ups,
  stale,
  locked,
  className
}: {
  ups: UpsStatus;
  stale: boolean;
  locked: boolean;
  className?: string;
}) => {
  const { t } = useTranslation();
  const values = ups.running && Object.keys(ups.values ?? {}).length > 0 ? ups.values : undefined;
  const badges = upsBadges(values?.['ups.status']);
  const [state, ...rest] = badges;
  // the bar goes by the battery: in use or low
  const battery =
    badges.find(({ key }) => key === 'lowBattery') ?? badges.find(({ key }) => key === 'onBattery');
  const charge = Number(values?.['battery.charge']);
  const runtime = Number(values?.['battery.runtime']);

  return (
    <Card
      icon={<BatteryChargingIcon size={18} />}
      title={t('settings.netServices.ups.title')}
      badge={
        state ? (
          <StatusBadge tone={state.tone}>{t(`dashboard.ups.${state.key}`)}</StatusBadge>
        ) : undefined
      }
      settings="services-ups"
      locked={locked}
      className={className}
    >
      {!values ? (
        <p className="text-fg-muted m-0 text-sm">
          {t(
            ups.running
              ? 'settings.netServices.ups.noValues'
              : 'settings.netServices.ups.notRunningHint'
          )}
        </p>
      ) : (
        <>
          {rest.length > 0 && (
            <div className="flex flex-wrap gap-x-3 gap-y-1">
              {rest.map(({ key, tone }) => (
                <StatusBadge key={key} tone={tone}>
                  {t(`dashboard.ups.${key}`)}
                </StatusBadge>
              ))}
            </div>
          )}
          {Number.isFinite(charge) && values['battery.charge'] && (
            <div>
              <div className="flex items-baseline justify-between gap-3">
                <span className="text-2xl font-medium tabular-nums">{charge} %</span>
              </div>
              <Progress
                percent={Math.max(0, Math.min(100, charge))}
                showInfo={false}
                size="small"
                aria-label={t('dashboard.ups.charge')}
                strokeColor={`var(--color-${battery?.tone ?? 'success'})`}
                railColor="var(--color-neutral-700)"
              />
            </div>
          )}
          <dl className="m-0">
            {runtime > 0 && (
              <Line label={t('dashboard.ups.runtime')}>
                {t('dashboard.ups.minutes', { count: Math.round(runtime / 60) })}
              </Line>
            )}
            {!state && values['ups.status'] && (
              <Line label={t('dashboard.ups.state')}>{values['ups.status']}</Line>
            )}
            {values['ups.load'] && (
              <Line label={t('dashboard.ups.load')}>{values['ups.load']} %</Line>
            )}
            {values['device.model'] && (
              <Line label={t('dashboard.ups.model')}>{values['device.model']}</Line>
            )}
          </dl>
        </>
      )}
      {stale && <Stale />}
    </Card>
  );
};

// What other programs and the camera page are given: the RTSP addresses, to
// copy, and the USB camera.
const StreamCard = ({
  rtsp,
  stale,
  camera,
  locked,
  className
}: {
  rtsp?: RtspSettings;
  stale: boolean;
  camera: boolean;
  locked: boolean;
  className?: string;
}) => {
  const { t } = useTranslation();
  const tr = (key: string) => t(`settings.netServices.rtsp.${key}`);
  const way = wayOf(locked);
  const [copied, setCopied] = useState('');
  const on = rtsp?.enabled === true;
  const linked = on && !!rtsp.password;

  const copy = (path: string) => {
    if (!rtsp) return;
    // An IPv6 literal comes with its brackets.
    const address = `rtsp://${rtsp.username}:${rtsp.password}@${window.location.hostname}:${rtsp.port}${path}`;
    void writeClipboardText(address)
      .then(() => {
        setCopied(path);
        window.setTimeout(() => setCopied(''), 1500);
      })
      .catch(() => void message.error(t('error.requestFailed')));
  };
  const address = (label: string, path: string) => (
    <div className="border-line flex items-center justify-between gap-3 border-t py-1 text-sm first:border-t-0">
      <span className="text-fg-muted min-w-0 truncate">{label}</span>
      <span className="flex min-w-0 items-center gap-1">
        <code className="text-fg min-w-0 truncate text-xs">{path}</code>
        <IconButton
          label={tr(copied === path ? 'copied' : 'copy')}
          icon={<CopyIcon size={16} />}
          onClick={() => copy(path)}
        />
      </span>
    </div>
  );

  return (
    <Card
      icon={<CastIcon size={18} />}
      title={t('overview.scenarios.streamTitle')}
      badge={
        on && rtsp.running ? (
          <StatusBadge tone={rtsp.streaming ? 'success' : 'neutral'}>
            {tr(rtsp.streaming ? 'streaming' : 'waiting')}
          </StatusBadge>
        ) : undefined
      }
      settings={rtsp ? 'services-rtsp' : undefined}
      locked={locked}
      className={className}
    >
      {on && rtsp.error && <p className="text-danger m-0 text-sm">{rtsp.error}</p>}
      {linked ? (
        <div>
          {address(t('overview.screen.title'), rtsp.path)}
          {address(tr('cameraLink'), rtsp.cameraPath)}
        </div>
      ) : (
        rtsp &&
        !on && <p className="text-fg-muted m-0 text-sm">{t('overview.scenarios.rtspOff')}</p>
      )}
      {rtsp && stale && <Stale />}
      {camera && (
        <Link to={settingsPath('camera')} state={cameFrom('/overview')} {...way.props}>
          <Button block disabled={locked}>
            {t('camera.title')}
          </Button>
        </Link>
      )}
    </Card>
  );
};

// The cards of what is in use, beside the remote console and the host.
export const ScenarioCards = ({
  scenarios,
  locked,
  className
}: {
  scenarios: Scenarios;
  locked: boolean;
  className?: string;
}) => {
  const { ups, rtsp, camera, stale } = scenarios;
  return (
    <>
      {(ups?.enabled || ups?.running) && (
        <UpsCard ups={ups} stale={stale.ups} locked={locked} className={className} />
      )}
      {(rtsp?.enabled || camera) && (
        <StreamCard
          rtsp={rtsp}
          stale={stale.rtsp}
          camera={camera}
          locked={locked}
          className={className}
        />
      )}
    </>
  );
};

const hiddenKey = 'nano-kvm-overview-suggestions-hidden';
const readHidden = () => {
  try {
    return localStorage.getItem(hiddenKey) === '1';
  } catch {
    return false;
  }
};

// What the device can also do and is not set up for, an administrator's: each
// leads to the page that switches it on. Hidden in this browser once closed.
export const Suggestions = ({ scenarios, locked }: { scenarios: Scenarios; locked: boolean }) => {
  const { t } = useTranslation();
  const atx = useAtomValue(atxEnabledAtom);
  const atxLeds = useAtomValue(atxLedsAtom);
  const [hidden, setHidden] = useState(readHidden);
  const way = wayOf(locked);
  if (hidden || !scenarios.known) return null;

  const items = [
    scenarios.ups &&
      !scenarios.ups.enabled &&
      !scenarios.ups.running && {
        tab: 'services-ups',
        icon: <BatteryChargingIcon size={16} />,
        title: t('settings.netServices.ups.title')
      },
    scenarios.rtsp &&
      !scenarios.rtsp.enabled && {
        tab: 'services-rtsp',
        icon: <CastIcon size={16} />,
        title: t('settings.netServices.rtsp.enable')
      },
    // ATX not used at all: neither the host's buttons nor its LEDs.
    atx === false &&
      atxLeds === false && {
        tab: 'host-power',
        icon: <PowerIcon size={16} />,
        title: t('settings.device.atx.title')
      }
  ].filter((item) => !!item);
  if (items.length === 0) return null;

  const hide = () => {
    setHidden(true);
    try {
      localStorage.setItem(hiddenKey, '1');
    } catch {
      /* hidden until the page is opened again */
    }
  };

  return (
    <section aria-labelledby="overview-suggestions" className="flex flex-col gap-2">
      <div className="flex items-center gap-1">
        <h3 id="overview-suggestions" className="text-fg-muted m-0 text-xs font-medium">
          {t('overview.scenarios.moreTitle')}
        </h3>
        <IconButton
          label={t('overview.scenarios.moreHide')}
          icon={<XIcon size={14} />}
          onClick={hide}
        />
      </div>
      <div className="flex flex-wrap gap-2">
        {items.map((item) => (
          <Link
            key={item.tab}
            to={settingsPath(item.tab)}
            state={cameFrom('/overview')}
            {...way.props}
            className={clsx(
              'border-line text-fg hover:bg-surface flex min-h-9 items-center gap-2 rounded-lg border border-dashed px-3 text-sm no-underline',
              way.className
            )}
          >
            <span className="text-fg-muted flex">{item.icon}</span>
            <span>{item.title}</span>
            <PlusIcon size={14} className="text-fg-muted" aria-hidden="true" />
          </Link>
        ))}
      </div>
    </section>
  );
};
