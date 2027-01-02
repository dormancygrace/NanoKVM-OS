import { useEffect, useState, type ReactNode } from 'react';
import { Tooltip } from 'antd';
import clsx from 'clsx';
import { useAtomValue } from 'jotai';
import {
  ArrowLeftIcon,
  CableIcon,
  ChevronRightIcon,
  DiscIcon,
  FolderOpenIcon,
  InfoIcon,
  LayoutDashboardIcon,
  LogsIcon,
  MonitorIcon,
  MonitorUpIcon,
  PanelLeftCloseIcon,
  PanelLeftOpenIcon,
  ScrollTextIcon,
  SettingsIcon,
  SquareTerminalIcon,
  UsbIcon,
  WebcamIcon
} from 'lucide-react';
import { useTranslation } from 'react-i18next';
import { Link } from 'react-router-dom';

import { filesAvailable } from '@/api/files.ts';
import { getVirtualDevice, usbCompositionChangedEvent } from '@/api/virtual-device.ts';
import { getInfo } from '@/api/vm.ts';
import { brandingAtom, brandingFavicon } from '@/jotai/branding';
import { webTitleAtom } from '@/jotai/settings.ts';
import { useComputerAgent } from '@/hooks/useComputerAgent.ts';
import type { Scenarios } from '@/hooks/useScenarios.ts';
import { useVirtualDisk } from '@/hooks/useVirtualDisk.ts';
import { Robot } from '@/components/icons/robot.tsx';
import type { SettingsFrame } from '@/pages/desktop/menu/settings';
import { SessionActions } from '@/pages/desktop/menu/settings/session-actions.tsx';
import styles from '@/pages/desktop/menu/settings/sidebar.module.css';
import type { SettingsGroup } from '@/pages/desktop/menu/settings/tabs.ts';

import { settingsPath, wayOf } from './paths.ts';
import { SearchField, SearchResults } from './settings-home.tsx';

const row = 'box-border min-h-9 w-full rounded-lg px-3';

// The navigation beside every page, in one of two modes, so that neither
// list is longer than the window. work: the overview, the remote screen and
// what is done to the host, and a row that leads to the settings. settings:
// the way back, the search and the settings as one tree, a group open at a
// time. An entry is there whenever the device can do it and the account may:
// one that is not set up yet is dimmed and says so, and its page leads to
// the setting. What only shows a state (a UPS, a stream) is a card of the
// overview and a page of the settings, not an entry here. active: the
// settings page that is open, if one is; view: the page that is open
// otherwise. collapsed: a strip of icons, the same in both modes, which
// leaves the page (the remote screen above all) the width. About is a page
// of the settings: it is below their list, and not in the work's.
export const Sidebar = ({
  frame,
  mode,
  back,
  active,
  view,
  terminal,
  collapsed,
  onCollapse,
  admin,
  scenarios,
  query,
  onQuery,
  onOpen
}: {
  frame: SettingsFrame;
  mode: 'work' | 'settings';
  // where the settings go back to: the page that was open before them
  back: string;
  active?: string;
  view: 'overview' | 'status' | 'settings' | 'screen' | 'agent' | 'media' | 'terminal' | 'log';
  // what the open terminal is attached to (shell, usb, serial), if the
  // address names it
  terminal?: string;
  collapsed: boolean;
  onCollapse: () => void;
  admin: boolean;
  // what is there besides the remote console (a camera): an entry each
  scenarios: Scenarios;
  query: string;
  onQuery: (query: string) => void;
  // opens a page found by the search
  onOpen: (id: string) => void;
}) => {
  const { t } = useTranslation();
  const branding = useAtomValue(brandingAtom);
  const webTitle = useAtomValue(webTitleAtom);
  const [deviceModel, setDeviceModel] = useState<string>();
  useEffect(() => {
    let active = true;
    getInfo()
      .then((rsp) => {
        if (active && rsp.code === 0) setDeviceModel(rsp.data.model);
      })
      .catch(() => {});
    return () => {
      active = false;
    };
  }, []);
  const locked = frame.locked;
  const way = wayOf(locked);
  // The files of /data: shown only where the device has it.
  const [dataFiles, setDataFiles] = useState(false);
  const disk = useVirtualDisk();
  // Terminal opens as a group of the tree does: its terminals under it.
  // (open with a terminal on the page until it is folded by hand)
  const [folded, setFolded] = useState<boolean>();
  const terminals = folded === undefined ? view === 'terminal' : !folded;
  const [usbSerial, setUsbSerial] = useState<boolean>();
  const computer = useComputerAgent();
  useEffect(() => {
    if (!admin) return;
    let live = true;
    const read = () =>
      getVirtualDevice()
        .then((rsp) => live && rsp.code === 0 && setUsbSerial(rsp.data?.serial === true))
        .catch(() => undefined);
    void read();
    window.addEventListener(usbCompositionChangedEvent, read);
    return () => {
      live = false;
      window.removeEventListener(usbCompositionChangedEvent, read);
    };
  }, [admin]);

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

  // note: why the entry is dimmed (it is not set up); shown on hover
  const link = (
    to: string,
    icon: ReactNode,
    title: string,
    current: boolean,
    note?: string,
    // under an entry that opens, as the pages of a settings group are
    child = false
  ) => {
    const item = (
      <Link
        key={to}
        to={to}
        aria-current={current ? 'page' : undefined}
        aria-label={collapsed ? title : undefined}
        title={!collapsed && note ? `${title}: ${note}` : undefined}
        {...way.props}
        className={clsx(
          styles.item,
          'text-fg flex items-center gap-3 text-sm no-underline',
          collapsed
            ? 'size-10 justify-center rounded-lg'
            : child
              ? 'ml-5 box-border min-h-9 w-[calc(100%-1.25rem)] rounded-lg px-3'
              : row,
          way.className
        )}
      >
        <span className={clsx('flex shrink-0', note && 'opacity-50')}>{icon}</span>
        {!collapsed && (
          <span className={clsx('min-w-0 flex-1 truncate', note && 'opacity-50')}>{title}</span>
        )}
      </Link>
    );
    return collapsed ? (
      <Tooltip key={to} title={note ? `${title}: ${note}` : title} placement="right">
        {item}
      </Tooltip>
    ) : (
      item
    );
  };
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
            <div className="min-w-0">
              <div className="text-fg-strong truncate text-lg font-semibold">
                {webTitle || 'NanoKVM OS'}
              </div>
              {deviceModel && (
                <div className="text-fg-muted truncate text-xs" title={deviceModel}>
                  {deviceModel}
                </div>
              )}
            </div>
          </Link>
          {collapse}
        </div>
      )}
      {!collapsed && mode === 'settings' && (
        <div className="space-y-2 px-2 pb-3">
          <Link
            to={back}
            {...way.props}
            className={clsx(
              styles.item,
              'text-fg-muted hover:text-fg flex items-center gap-3 text-sm no-underline',
              row,
              way.className
            )}
          >
            <ArrowLeftIcon size={18} className="shrink-0" />
            <span className="min-w-0 flex-1 truncate">{t('overview.backToWork')}</span>
          </Link>
          <Link
            to="/settings"
            {...way.props}
            className={clsx(
              'text-fg-strong block px-3 text-base font-semibold no-underline',
              way.className
            )}
          >
            {t('settings.title')}
          </Link>
          <div className="px-1">
            <SearchField value={query} onChange={onQuery} />
          </div>
        </div>
      )}
      <nav
        aria-label={t('overview.sections')}
        className={clsx(
          'min-h-0 flex-1 space-y-0.5 overflow-y-auto pb-3',
          collapsed ? 'flex flex-col items-center' : 'px-2'
        )}
      >
        {!collapsed && mode === 'settings' ? (
          query.trim() ? (
            <SearchResults frame={frame} query={query} onOpen={onOpen} />
          ) : (
            frame.entries
              .filter(
                (entry) =>
                  entry.id !== 'dashboard' &&
                  entry.id !== 'about' &&
                  !entry.hidden &&
                  (!entry.group || frame.expanded.has(entry.group))
              )
              .map((entry) => {
                const expanded = entry.isGroup
                  ? frame.expanded.has(entry.id as SettingsGroup)
                  : undefined;
                const current =
                  active !== undefined &&
                  (active === entry.id || frame.collection === entry.id || frame.set === entry.id);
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
                        className={clsx('shrink-0 transition-transform', expanded && 'rotate-90')}
                      />
                    )}
                  </button>
                );
              })
          )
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
            {admin &&
              (collapsed ? (
                link(
                  '/terminal',
                  <SquareTerminalIcon size={18} />,
                  t('terminal.title'),
                  view === 'terminal'
                )
              ) : (
                <>
                  <button
                    type="button"
                    aria-expanded={terminals}
                    className={clsx(
                      styles.item,
                      'text-fg flex items-center gap-3 text-left text-sm',
                      row
                    )}
                    onClick={() => setFolded(terminals)}
                  >
                    <SquareTerminalIcon size={18} className="shrink-0" />
                    <span className="min-w-0 flex-1 truncate">{t('terminal.title')}</span>
                    <ChevronRightIcon
                      size={12}
                      className={clsx('shrink-0 transition-transform', terminals && 'rotate-90')}
                    />
                  </button>
                  {terminals && (
                    <>
                      {link(
                        '/terminal/shell',
                        <SquareTerminalIcon size={16} />,
                        'NanoKVM',
                        view === 'terminal' && terminal === 'shell',
                        undefined,
                        true
                      )}
                      {/* Without the serial function in the USB composition: to where it is set. */}
                      {link(
                        usbSerial === false ? settingsPath('usb-composition') : '/terminal/usb',
                        <UsbIcon size={16} />,
                        t('terminal.usbSerial'),
                        view === 'terminal' && terminal === 'usb',
                        usbSerial === false ? t('media.notSetUp') : undefined,
                        true
                      )}
                      {link(
                        '/terminal/serial',
                        <CableIcon size={16} />,
                        t('terminal.serialPort'),
                        view === 'terminal' && terminal === 'serial',
                        undefined,
                        true
                      )}
                      {/* While the program on the computer offers it. */}
                      {computer.terminal &&
                        link(
                          '/terminal/computer',
                          <MonitorUpIcon size={16} />,
                          t('computer.terminal'),
                          view === 'terminal' && terminal === 'computer',
                          undefined,
                          true
                        )}
                    </>
                  )}
                </>
              ))}
            {admin &&
              link(
                '/media',
                <DiscIcon size={18} />,
                t('media.title'),
                view === 'media',
                disk === false ? t('media.notSetUp') : undefined
              )}
            {admin &&
              dataFiles &&
              link(
                settingsPath('files'),
                <FolderOpenIcon size={18} />,
                t('settings.files.menu'),
                active === 'files'
              )}
            {scenarios.log &&
              link('/computer-log', <LogsIcon size={18} />, t('computerLog.title'), view === 'log')}
            {admin &&
              link(
                settingsPath('system-events'),
                <ScrollTextIcon size={18} />,
                t('settings.events.title'),
                active === 'system-events'
              )}
            {collapsed &&
              link(
                '/settings',
                <SettingsIcon size={18} />,
                t('settings.title'),
                view === 'settings'
              )}
          </>
        )}
      </nav>
      {collapsed ? (
        <div className="pb-3">{collapse}</div>
      ) : (
        <div className="space-y-0.5 px-2 pb-2">
          {mode === 'work' && (
            <Link
              to="/settings"
              {...way.props}
              className={clsx(
                styles.item,
                'text-fg flex items-center gap-3 text-sm no-underline',
                row,
                way.className
              )}
            >
              <span className="relative flex shrink-0">
                <SettingsIcon size={18} />
                {frame.entries.some((entry) => entry.marked) && (
                  <span
                    aria-hidden
                    className="absolute -top-0.5 -right-0.5 size-2 rounded-full bg-blue-500"
                  />
                )}
              </span>
              <span className="min-w-0 flex-1 truncate">{t('settings.title')}</span>
              <ChevronRightIcon size={12} className="shrink-0" />
            </Link>
          )}
          {mode === 'settings' &&
            link(
              settingsPath('about'),
              <InfoIcon size={18} />,
              t('settings.about.title'),
              active !== undefined && (active === 'about' || frame.collection === 'about')
            )}
          <SessionActions isAdmin={admin} disabled={locked} mobile={false} />
        </div>
      )}
    </aside>
  );
};
