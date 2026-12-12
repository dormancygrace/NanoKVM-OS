import { useEffect, useState, type ReactNode } from 'react';
import { Tooltip } from 'antd';
import clsx from 'clsx';
import { useAtomValue } from 'jotai';
import {
  BatteryChargingIcon,
  CastIcon,
  ChevronRightIcon,
  FolderOpenIcon,
  LayoutDashboardIcon,
  MonitorIcon,
  PanelLeftCloseIcon,
  PanelLeftOpenIcon,
  ScrollTextIcon,
  SettingsIcon,
  WebcamIcon
} from 'lucide-react';
import { useTranslation } from 'react-i18next';
import { Link } from 'react-router-dom';

import { filesAvailable } from '@/api/files.ts';
import { brandingAtom, brandingFavicon } from '@/jotai/branding';
import { webTitleAtom } from '@/jotai/settings.ts';
import type { Scenarios } from '@/hooks/useScenarios.ts';
import { Robot } from '@/components/icons/robot.tsx';
import { DownloadImage } from '@/pages/desktop/menu/download.tsx';
import { Image } from '@/pages/desktop/menu/image';
import type { SettingsFrame } from '@/pages/desktop/menu/settings';
import { SessionActions } from '@/pages/desktop/menu/settings/session-actions.tsx';
import styles from '@/pages/desktop/menu/settings/sidebar.module.css';
import type { SettingsGroup } from '@/pages/desktop/menu/settings/tabs.ts';
import { Terminal } from '@/pages/desktop/menu/terminal';

import { settingsPath, wayOf } from './paths.ts';
import { SearchField, SearchResults } from './settings-home.tsx';

const row = 'box-border min-h-9 w-full rounded-lg px-3';

// The navigation beside every page: the overview, the remote screen and what
// is done to the host, then every page of the settings as one tree. active:
// the settings page that is open, if one is; view: the page that is open
// otherwise. collapsed: a strip of icons, which leaves the page (the remote
// screen above all) the width.
export const Sidebar = ({
  frame,
  active,
  view,
  collapsed,
  onCollapse,
  admin,
  scenarios,
  query,
  onQuery,
  onOpen
}: {
  frame: SettingsFrame;
  active?: string;
  view: 'overview' | 'status' | 'settings' | 'screen' | 'agent';
  collapsed: boolean;
  onCollapse: () => void;
  admin: boolean;
  // what is in use besides the remote console: an entry each
  scenarios: Scenarios;
  query: string;
  onQuery: (query: string) => void;
  // opens a page found by the search
  onOpen: (id: string) => void;
}) => {
  const { t } = useTranslation();
  const branding = useAtomValue(brandingAtom);
  const webTitle = useAtomValue(webTitleAtom);
  const locked = frame.locked;
  const way = wayOf(locked);
  // The files of /data: shown only where the device has it.
  const [dataFiles, setDataFiles] = useState(false);

  useEffect(() => {
    if (!admin) return;
    let live = true;
    filesAvailable()
      .then((rsp) => live && setDataFiles(rsp.code === 0 && rsp.data.available))
      .catch(() => undefined);
    return () => {
      live = false;
    };
  }, [admin]);

  const link = (to: string, icon: ReactNode, title: string, current: boolean) => {
    const item = (
      <Link
        key={to}
        to={to}
        aria-current={current ? 'page' : undefined}
        aria-label={collapsed ? title : undefined}
        {...way.props}
        className={clsx(
          styles.item,
          'text-fg flex items-center gap-3 text-sm no-underline',
          collapsed ? 'size-10 justify-center rounded-lg' : row,
          way.className
        )}
      >
        {icon}
        {!collapsed && <span className="truncate">{title}</span>}
      </Link>
    );
    return collapsed ? (
      <Tooltip key={to} title={title} placement="right">
        {item}
      </Tooltip>
    ) : (
      item
    );
  };
  // An item that opens a menu of its own, as a row or as an icon of the strip.
  const menu = collapsed ? 'text-fg size-10 justify-center rounded-lg!' : clsx(row, 'text-fg');
  const collapse = (
    <Tooltip title={t(collapsed ? 'overview.expand' : 'overview.collapse')} placement="right">
      <button
        type="button"
        aria-label={t(collapsed ? 'overview.expand' : 'overview.collapse')}
        aria-expanded={!collapsed}
        className={clsx(
          styles.item,
          'text-fg-muted hover:text-fg flex size-8 shrink-0 items-center justify-center rounded-lg'
        )}
        onClick={onCollapse}
      >
        {collapsed ? <PanelLeftOpenIcon size={18} /> : <PanelLeftCloseIcon size={18} />}
      </button>
    </Tooltip>
  );

  return (
    <aside
      className={clsx(
        'border-line bg-panel flex shrink-0 flex-col border-r',
        collapsed ? 'w-14 items-center' : 'w-64'
      )}
    >
      {collapsed ? (
        <Link
          to="/overview"
          aria-label={webTitle || 'NanoKVM OS'}
          {...way.props}
          className={clsx('flex h-14 shrink-0 items-center justify-center', way.className)}
        >
          <img src={brandingFavicon(branding)} alt="" className="size-8 shrink-0" />
        </Link>
      ) : (
        <div className="flex h-14 shrink-0 items-center gap-1 pr-2 pl-4">
          <Link
            to="/overview"
            {...way.props}
            className={clsx('flex min-w-0 flex-1 items-center gap-3 no-underline', way.className)}
          >
            <img src={brandingFavicon(branding)} alt="" className="size-8 shrink-0" />
            <span className="text-fg-strong truncate text-lg font-semibold">
              {webTitle || 'NanoKVM OS'}
            </span>
          </Link>
          {collapse}
        </div>
      )}
      {!collapsed && (
        <div className="px-3 pb-3">
          <SearchField value={query} onChange={onQuery} />
        </div>
      )}
      <nav
        aria-label={t('overview.sections')}
        className={clsx(
          'min-h-0 flex-1 [scrollbar-width:thin] space-y-0.5 overflow-y-auto pb-3',
          collapsed ? 'flex flex-col items-center' : 'px-2'
        )}
      >
        {query.trim() && !collapsed ? (
          <SearchResults frame={frame} query={query} onOpen={onOpen} />
        ) : (
          <>
            {link(
              '/overview',
              <LayoutDashboardIcon size={18} />,
              t('overview.title'),
              view === 'overview' || view === 'status'
            )}
            {link(
              '/screen',
              <MonitorIcon size={18} />,
              t('overview.screen.title'),
              view === 'screen'
            )}
            {admin && link('/agent', <Robot size={18} />, t('picoclaw.title'), view === 'agent')}
            {scenarios.camera &&
              link(
                settingsPath('camera'),
                <WebcamIcon size={18} />,
                t('camera.title'),
                active === 'camera'
              )}
            {(scenarios.ups?.enabled || scenarios.ups?.running) &&
              link(
                settingsPath('services-ups'),
                <BatteryChargingIcon size={18} />,
                t('settings.netServices.ups.title'),
                active === 'services-ups'
              )}
            {scenarios.rtsp?.enabled &&
              link(
                settingsPath('services-rtsp'),
                <CastIcon size={18} />,
                'RTSP',
                active === 'services-rtsp'
              )}
            {admin && <Terminal label={!collapsed} className={menu} placement="rightTop" />}
            <Image label={!collapsed} className={menu} tooltipPlacement="right" />
            {admin && <DownloadImage label={!collapsed} className={menu} placement="rightTop" />}
            {admin &&
              dataFiles &&
              link(
                settingsPath('files'),
                <FolderOpenIcon size={18} />,
                t('settings.files.menu'),
                active === 'files'
              )}
            {admin &&
              link(
                settingsPath('system-events'),
                <ScrollTextIcon size={18} />,
                t('settings.events.title'),
                active === 'system-events'
              )}
            {collapsed ? (
              link(
                '/settings',
                <SettingsIcon size={18} />,
                t('settings.title'),
                view === 'settings'
              )
            ) : (
              <>
                <Link
                  to="/settings"
                  {...way.props}
                  className={clsx(
                    'text-fg-muted hover:text-fg block px-3 pt-4 pb-1.5 text-xs font-semibold tracking-wide uppercase no-underline',
                    way.className
                  )}
                >
                  {t('settings.title')}
                </Link>
                {frame.entries
                  .filter(
                    (entry) =>
                      entry.id !== 'dashboard' &&
                      !entry.hidden &&
                      (!entry.group || frame.expanded.has(entry.group))
                  )
                  .map((entry) => {
                    const expanded = entry.isGroup
                      ? frame.expanded.has(entry.id as SettingsGroup)
                      : undefined;
                    const current =
                      active !== undefined &&
                      (active === entry.id || frame.collection === entry.id);
                    return (
                      <button
                        key={entry.id}
                        type="button"
                        disabled={locked}
                        aria-current={current ? 'page' : undefined}
                        aria-expanded={expanded}
                        className={clsx(
                          styles.item,
                          'text-fg flex items-center gap-3 text-left text-sm',
                          entry.group ? 'ml-5 min-h-9 w-[calc(100%-1.25rem)] rounded-lg px-3' : row
                        )}
                        onClick={() => frame.open(entry.id)}
                      >
                        <span className="relative flex size-[18px] shrink-0 items-center justify-center">
                          {entry.icon}
                          {entry.marked && (
                            <span
                              aria-hidden
                              className="absolute -top-0.5 -right-0.5 size-2 rounded-full bg-blue-500"
                            />
                          )}
                        </span>
                        <span className="min-w-0 flex-1 truncate">{entry.title}</span>
                        {expanded !== undefined && (
                          <ChevronRightIcon
                            size={12}
                            className={clsx(
                              'shrink-0 transition-transform',
                              expanded && 'rotate-90'
                            )}
                          />
                        )}
                      </button>
                    );
                  })}
              </>
            )}
          </>
        )}
      </nav>
      {collapsed ? (
        <div className="pb-3">{collapse}</div>
      ) : (
        <div className="px-2 pb-2">
          <SessionActions isAdmin={admin} disabled={locked} mobile={false} />
        </div>
      )}
    </aside>
  );
};
