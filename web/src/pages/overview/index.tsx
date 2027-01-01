import { Suspense, useCallback, useEffect, useRef, useState } from 'react';
import { useAuth } from '@/contexts/auth.ts';
import { Button, Tooltip } from 'antd';
import clsx from 'clsx';
import { useAtom, useAtomValue, useSetAtom } from 'jotai';
import {
  ArrowLeftIcon,
  ArrowUpRightIcon,
  LayoutDashboardIcon,
  MaximizeIcon,
  MonitorIcon,
  SettingsIcon
} from 'lucide-react';
import { ErrorBoundary } from 'react-error-boundary';
import { useTranslation } from 'react-i18next';
import {
  Link,
  Navigate,
  useBlocker,
  useLocation,
  useMatch,
  useNavigate,
  useSearchParams
} from 'react-router-dom';

import { atxLedsFromStatus } from '@/lib/atx.ts';
import { adoptLiveCapture } from '@/lib/capture-control.ts';
import { openConsoleWindow, rememberConsoleWindowSize } from '@/lib/console-window.ts';
import { subscribeLiveStatus } from '@/lib/live-status.ts';
import { retryableLazy } from '@/lib/retryable-lazy.ts';
import { atxEnabledAtom, atxLedsAtom, atxLocalChange } from '@/jotai/atx.ts';
import { brandingAtom, brandingFavicon } from '@/jotai/branding';
import {
  consoleBarSlotAtom,
  hostLedStatusVisibleAtom,
  settingsRequestAtom,
  webTitleAtom
} from '@/jotai/settings.ts';
import { useDeviceTime } from '@/hooks/useDeviceTime.ts';
import { useMediaQuery } from '@/hooks/useMediaQuery.ts';
import { useScenarios, type Scenarios } from '@/hooks/useScenarios.ts';
import { Head } from '@/components/head.tsx';
import { KvmChannelBadge } from '@/components/kvm-channel-badge.tsx';
import { LazyError } from '@/components/lazy-error.tsx';
import { ThemeToggle } from '@/components/theme-toggle.tsx';
import { dismissConfirmations } from '@/components/ui/confirm.ts';
import { PageLoading } from '@/components/ui/page-loading.tsx';
import { toggleFullscreen, useFullscreen } from '@/pages/desktop/menu/fullscreen/state.ts';
import { BrowserImageGuard } from '@/pages/desktop/menu/image/browser-guard.tsx';
import { useBrowserImages } from '@/pages/desktop/menu/image/browser-sessions.ts';
import { Power } from '@/pages/desktop/menu/power';
import { Settings, type SettingsFrame } from '@/pages/desktop/menu/settings';
import { Dashboard } from '@/pages/desktop/menu/settings/dashboard';
import { SessionActions } from '@/pages/desktop/menu/settings/session-actions.tsx';
import { resolveSettingsTab, settingsGroupOf } from '@/pages/desktop/menu/settings/tabs.ts';

import { HostSensorsCard } from './host-sensors-card.tsx';
import { HostActions, HostCard, HostState } from './host.tsx';
import { KvmSwitchCard } from './kvm-card.tsx';
import { Media } from './media.tsx';
import { cameFrom, cameFromOf, settingsGroupPath, settingsPath, wayOf } from './paths.ts';
import { ScenarioCards, Suggestions } from './scenarios.tsx';
import { ScreenButton, ScreenPreview } from './screen-preview.tsx';
import { SearchField, SearchResults, SettingsHome } from './settings-home.tsx';
import { Sidebar } from './sidebar.tsx';
import { UpdateTrialNotification } from './update-trial-notification.tsx';

// The remote screen and the assistant come with their own chunks: the pages
// around them do not wait for the video player. An update of the device takes
// the old chunks away: a page opened before it then offers to load the new one.
const tools = {
  screen: retryableLazy(() =>
    import('@/pages/desktop').then((module) => ({ default: module.Desktop }))
  ),
  agent: retryableLazy(() =>
    import('@/pages/agent').then((module) => ({ default: module.AgentPage }))
  ),
  terminal: retryableLazy(() =>
    import('@/pages/terminal').then((module) => ({ default: module.Terminal }))
  ),
  log: retryableLazy(() =>
    import('@/pages/computer-log').then((module) => ({ default: module.ComputerLogPage }))
  )
};
const Desktop = tools.screen.Component;
const AgentPage = tools.agent.Component;
const Terminal = tools.terminal.Component;
const ComputerLogPage = tools.log.Component;

type View = 'overview' | 'status' | 'settings' | 'screen' | 'agent' | 'media' | 'terminal' | 'log';

// Pages at a settings address that are rows of the work: the navigation stays
// as it is when one of them opens.
const workPages = ['files', 'camera', 'system-events'];

const collapsedKey = 'nano-kvm-navigation-collapsed';
const readCollapsed = () => {
  try {
    return localStorage.getItem(collapsedKey) === '1';
  } catch {
    return false;
  }
};

// The state of the device and of the host. Beside the navigation it is one
// page. Where the navigation is at the bottom it is two: the host and what is
// done to it (overview), and the device (status).
const Overview = ({
  wide,
  view,
  admin,
  operator,
  locked,
  scenarios,
  open
}: {
  wide: boolean;
  view: View;
  admin: boolean;
  // may act on the computer (not a viewer): the KVM switch is theirs
  operator: boolean;
  locked: boolean;
  scenarios: Scenarios;
  open: (tab: string) => void;
}) => {
  return (
    <div className="flex max-w-[1400px] flex-col gap-4">
      {(wide || view === 'overview') && (
        <div className="flex flex-wrap items-start gap-4">
          {/* Two stacks, so that a short card leaves no hole beside a tall
              one. The first, a card wide: the screen and the way to another
              computer. (A stack's cards take its width by stretching.) With
              neither (the capture off, no switch) it is not there, and the
              second has the whole row. */}
          <div className="flex w-full flex-col gap-4 empty:hidden md:w-[414px] md:shrink-0">
            <ScreenPreview />
            {/* Also with the capture off: the console says so, and someone
                who may not switch it on still gets there. */}
            {!wide && <ScreenButton />}
            {!wide && (
              <HostActions
                admin={admin}
                locked={locked}
                camera={scenarios.camera}
                log={scenarios.log}
              />
            )}
            {operator && <KvmSwitchCard locked={locked} />}
          </div>
          {/* The second takes the rest of the row: the computer and its
              readings side by side, as tall as each other, where three tiles
              a row fit beside the host's card, one under the other where
              they do not, then the services' cards. */}
          <div className="flex w-full min-w-0 flex-col gap-4 md:min-w-[340px] md:flex-1 md:flex-row md:flex-wrap">
            <HostCard log={scenarios.log} className="md:grow md:basis-[380px]" />
            <HostSensorsCard admin={admin} locked={locked} className="md:grow md:basis-[436px]" />
            <ScenarioCards scenarios={scenarios} locked={locked} className="md:w-[380px]" />
          </div>
        </div>
      )}
      {admin && (wide || view === 'overview') && (
        <Suggestions scenarios={scenarios} locked={locked} />
      )}
      {/* What follows is the device's own state, not the computer's: both have
          a memory, an uptime and addresses, so a rule with the device's name
          keeps them apart. A narrow window has the two on tabs of their own. */}
      {wide && (
        <div className="mt-3 flex items-center gap-3">
          <h2 className="text-fg-muted m-0 text-xs font-semibold tracking-wider uppercase">
            NanoKVM
          </h2>
          <span aria-hidden className="border-line flex-1 border-t" />
        </div>
      )}
      {/* The UPS has its card above; a narrow window has it on the other tab. */}
      {(wide || view === 'status') && (
        <Dashboard navigate={open} caption={false} ups={false} overviewUps={scenarios.ups} />
      )}
    </div>
  );
};

// Every page: beside the navigation on a wide window, between a title and
// three tabs on a narrow one. The settings hand over their entries and the
// open page (frame); tab is the settings page in the address.
//
// The remote screen and the assistant are pages among the others, in the
// same place. They take the whole window where it has no navigation beside
// the page (a narrow one), in a window of their own (?popout=1, opened by
// the button in the title and, the screen, from the overview) and, the screen, in full screen. The elements
// around the page come and go; the page itself stays mounted through it: a
// video session is not started again for a change of its frame.
const Layout = ({ frame, tab }: { frame: SettingsFrame; tab?: string }) => {
  const { t } = useTranslation();
  const { account } = useAuth();
  const admin = account.role === 'admin';
  // A viewer watches: no power button (the server refuses it too).
  const canOperate = account.role !== 'viewer';
  const navigate = useNavigate();
  const { pathname, search, state } = useLocation();
  const [params] = useSearchParams();
  const wide = useMediaQuery('(min-width: 768px)');
  const branding = useAtomValue(brandingAtom);
  const webTitle = useAtomValue(webTitleAtom);
  const atx = useAtomValue(atxEnabledAtom) === true;
  const hostLedPanel = useAtomValue(hostLedStatusVisibleAtom);
  const setConsoleBarSlot = useSetAtom(consoleBarSlotAtom);
  const [query, setQuery] = useState('');
  const scenarios = useScenarios(admin);
  const scroll = useRef<HTMLElement>(null);

  const view: View = pathname.startsWith('/settings')
    ? 'settings'
    : pathname === '/status'
      ? 'status'
      : pathname === '/screen'
        ? 'screen'
        : pathname === '/agent'
          ? 'agent'
          : pathname === '/media'
            ? 'media'
            : pathname === '/terminal' || pathname.startsWith('/terminal/')
              ? 'terminal'
              : pathname === '/computer-log'
                ? 'log'
                : 'overview';
  // a page that fills its frame and does not scroll
  const tool = view === 'screen' || view === 'agent' || view === 'terminal' || view === 'log';
  // a page that takes the whole screen too
  const fills = view === 'screen' || view === 'terminal';
  const terminal = useMatch('/terminal/:kind')?.params.kind;
  const fullscreen = useFullscreen();
  // The log has its title and the tabs on a narrow window too.
  const alone =
    tool && ((!wide && view !== 'log') || params.get('popout') === '1' || (fills && fullscreen));
  const [collapsed, setCollapsed] = useState(readCollapsed);
  const toggleCollapsed = () => {
    const next = !collapsed;
    setCollapsed(next);
    try {
      localStorage.setItem(collapsedKey, next ? '1' : '0');
    } catch {
      /* collapsed until the page is opened again */
    }
  };
  // The page in a window of its own; this one goes back to the overview, so
  // that the device does not serve the same screen twice.
  const popOut = () => {
    const opened =
      view === 'screen'
        ? openConsoleWindow()
        : window.open(
            `${window.location.pathname}${window.location.search}#${pathname}?popout=1`,
            `nanokvm${pathname.replace('/', '-')}`,
            'popup,width=1280,height=800'
          );
    if (opened) navigate('/overview');
  };
  useEffect(() => (view === 'screen' ? rememberConsoleWindowSize() : undefined), [view]);
  const locked = frame.locked;
  const way = wayOf(locked);
  // a settings page is open
  const page = view === 'settings' && tab !== undefined;
  // What the navigation beside the page lists: the work, or the settings.
  // A page that is both a row of the work and a page of the settings (the
  // event log) keeps the list it was opened from.
  const wanted =
    view !== 'settings'
      ? 'work'
      : tab === undefined || !workPages.includes(tab)
        ? 'settings'
        : undefined;
  const [mode, setMode] = useState<'work' | 'settings'>(wanted ?? 'work');
  if (wanted && wanted !== mode) {
    setMode(wanted);
    // the search is of the settings
    if (wanted === 'work' && query) setQuery('');
  }
  // Where the settings go back to: the page they were opened from.
  const [workPath, setWorkPath] = useState('/overview');
  const here = `${pathname}${search}`;
  if (mode === 'work' && wanted !== 'settings' && workPath !== here) setWorkPath(here);
  const active = page ? frame.current : undefined;
  const asked = params.get('g');
  const group =
    view === 'settings' && !page
      ? frame.entries.find((entry) => entry.isGroup && entry.id === asked)?.id
      : undefined;
  const searching = query.trim() !== '';
  // Without the navigation beside it, the search shows what it finds in the
  // page.
  const results = !wide && view === 'settings' && !page && searching;

  useEffect(() => {
    scroll.current?.scrollTo({ top: 0, left: 0 });
  }, [pathname, search]);

  function openFound(id: string) {
    setQuery('');
    frame.open(id);
  }

  // Back from a settings page or a group. A page opened from the overview or
  // the status returns there. Otherwise one step up: the list a collection
  // item came from, the pages of its group, the settings.
  const from = page && !wide ? cameFromOf(state) : undefined;
  const parent = page ? settingsGroupOf(frame.current) : undefined;
  const back = from
    ? () => navigate(-1)
    : !page
      ? group
        ? () => navigate('/settings')
        : (view === 'media' || view === 'log') && !wide
          ? () => navigate('/overview')
          : undefined
      : frame.collection
        ? () => frame.open(frame.collection!)
        : wide
          ? undefined
          : () => navigate(parent ? settingsGroupPath(parent) : '/settings');
  const title =
    view === 'settings'
      ? page
        ? wide
          ? frame.pageTitle(frame.current)
          : // a tab goes by its row: the tabs above the page say which it is
            frame.title(frame.set ?? frame.current)
        : group
          ? frame.title(group)
          : t('settings.title')
      : view === 'screen'
        ? t('overview.screen.title')
        : view === 'agent'
          ? t('picoclaw.title')
          : view === 'media'
            ? t('media.title')
            : view === 'terminal'
              ? t('terminal.title')
              : view === 'log'
                ? t('computerLog.title')
                : view === 'status' && !wide
                  ? t('overview.status')
                  : t('overview.title');

  const backButton = back && (
    <Button
      type="text"
      aria-label={t('settings.back')}
      disabled={locked}
      icon={<ArrowLeftIcon size={18} />}
      onClick={back}
    />
  );

  const tabs: { to: string; view: View; icon: typeof MonitorIcon; title: string }[] = [
    { to: '/overview', view: 'overview', icon: MonitorIcon, title: t('overview.host.title') },
    { to: '/status', view: 'status', icon: LayoutDashboardIcon, title: t('overview.status') },
    { to: '/settings', view: 'settings', icon: SettingsIcon, title: t('settings.title') }
  ];

  // Older links opened these groups as lists. Their rows now have their own pages.
  if (
    view === 'settings' &&
    !page &&
    asked &&
    ['video', 'usb', 'kvmswitch', 'vpn', 'services'].includes(asked)
  )
    return <Navigate to={settingsPath(resolveSettingsTab(asked))} replace />;

  // The assistant, the drives and the terminal are an administrator's.
  if ((view === 'agent' || view === 'media' || view === 'terminal' || view === 'log') && !admin) {
    return <Navigate to="/overview" replace />;
  }

  const titleButton = (label: string, icon: typeof MonitorIcon, onClick: () => void) => {
    const Icon = icon;
    return (
      <Tooltip title={label}>
        <Button type="text" aria-label={label} icon={<Icon size={18} />} onClick={onClick} />
      </Tooltip>
    );
  };

  return (
    <div
      className={clsx(
        // no flash of the whole control under a finger
        'bg-page text-fg fixed inset-0 flex [-webkit-tap-highlight-color:transparent]',
        wide ? 'flex-row' : 'flex-col'
      )}
    >
      {!tool && <Head title={view === 'settings' ? t('settings.title') : t('overview.title')} />}
      {alone ? null : wide ? (
        <Sidebar
          key="navigation"
          frame={frame}
          mode={mode}
          back={workPath}
          active={active}
          view={view}
          terminal={terminal}
          collapsed={collapsed}
          onCollapse={toggleCollapsed}
          admin={admin}
          scenarios={scenarios}
          query={query}
          onQuery={setQuery}
          onOpen={openFound}
        />
      ) : (
        <header
          key="title"
          className="border-line bg-panel flex h-13 shrink-0 items-center gap-2 border-b px-3"
        >
          {backButton}
          {view === 'overview' && (
            <img src={brandingFavicon(branding)} alt="" className="size-7 shrink-0" />
          )}
          <span className="text-fg-strong min-w-0 flex-1 truncate text-base font-semibold">
            {view === 'overview' ? webTitle || 'NanoKVM OS' : title}
          </span>
          <HostState />
        </header>
      )}
      <div key="page" className="flex min-h-0 min-w-0 flex-1 flex-col">
        {wide && !alone && (
          <header className="group/title border-line bg-panel flex h-14 shrink-0 items-center gap-4 border-b px-6">
            {backButton}
            <h1
              className={clsx(
                'text-fg-strong m-0 min-w-0 truncate text-lg font-semibold',
                view !== 'screen' && 'flex-1'
              )}
            >
              {title}
              {/* The bar names the channel itself, for those who may change it. */}
              {view === 'screen' && (
                <span
                  data-undocked-only={canOperate || undefined}
                  className={clsx(
                    'inline-block pl-3 empty:hidden',
                    canOperate && 'group-has-[[data-docked]]/title:hidden'
                  )}
                >
                  <KvmChannelBadge />
                </span>
              )}
            </h1>
            {/* The console bar stands here while it has the room
                (hooks/useMenuDock.ts). */}
            {view === 'screen' && (
              <div
                key="console-bar"
                ref={setConsoleBarSlot}
                className="flex min-w-0 flex-1 justify-center"
              />
            )}
            {/* The bar has the power LED in its own panel. */}
            <div
              data-undocked-only={hostLedPanel || undefined}
              className={clsx(
                'shrink-0 empty:hidden',
                view === 'screen' && hostLedPanel && 'group-has-[[data-docked]]/title:hidden'
              )}
            >
              <HostState />
            </div>
            {tool && (
              <span className="flex items-center gap-1">
                {fills && titleButton(t('fullscreen.toggle'), MaximizeIcon, toggleFullscreen)}
                {titleButton(t('overview.popOut'), ArrowUpRightIcon, popOut)}
              </span>
            )}
            {atx && canOperate && view !== 'screen' && (
              <Power
                label
                placement="bottomRight"
                className="border-line text-fg min-h-8 rounded-lg border px-3"
              />
            )}
          </header>
        )}
        <main
          ref={scroll}
          className={clsx(
            'min-h-0 flex-1',
            // a page that fills its frame
            tool ? 'overflow-hidden' : 'overflow-y-auto p-4 md:p-6'
          )}
        >
          {tool && (
            <ErrorBoundary
              // another page has its own chunk and its own chance
              resetKeys={[view]}
              fallbackRender={({ resetErrorBoundary }) => (
                <LazyError
                  onRetry={() => {
                    tools[view].retry();
                    resetErrorBoundary();
                  }}
                />
              )}
            >
              <Suspense fallback={<PageLoading className="h-full" />}>
                {view === 'screen' ? (
                  <Desktop />
                ) : view === 'terminal' ? (
                  <Terminal alone={alone} kind={terminal} />
                ) : view === 'log' ? (
                  <ComputerLogPage />
                ) : (
                  <AgentPage alone={alone} />
                )}
              </Suspense>
            </ErrorBoundary>
          )}
          {(view === 'overview' || view === 'status') && (
            <Overview
              wide={wide}
              view={view}
              admin={admin}
              operator={canOperate}
              locked={locked}
              scenarios={scenarios}
              open={frame.open}
            />
          )}
          {view === 'media' && <Media onSetup={() => frame.open('usb-composition')} />}
          {view === 'settings' && !page && (
            <div className="flex flex-col gap-4">
              {!wide && <SearchField value={query} onChange={setQuery} />}
              {results ? (
                <SearchResults card frame={frame} query={query} onOpen={openFound} />
              ) : (
                <SettingsHome frame={frame} group={group} />
              )}
              {!wide && !results && !group && (
                <div className="max-w-[600px]">
                  <SessionActions isAdmin={admin} disabled={locked} mobile />
                </div>
              )}
            </div>
          )}
          {page && (
            <div
              className={clsx(
                'mx-auto w-full',
                tab === 'network-firewall' ? 'max-w-[1000px]' : tab !== 'camera' && 'max-w-[600px]'
              )}
            >
              {frame.content}
            </div>
          )}
        </main>
      </div>
      {!wide && !alone && (
        <nav
          aria-label={t('overview.navigation')}
          className="border-line bg-panel flex shrink-0 border-t pb-[env(safe-area-inset-bottom)]"
        >
          {tabs.map((item) => (
            <Link
              key={item.view}
              to={item.to}
              aria-current={view === item.view ? 'page' : undefined}
              {...way.props}
              className={clsx(
                'text-fg-muted aria-[current=page]:text-info flex h-14 flex-1 flex-col items-center justify-center gap-0.5 text-xs no-underline aria-[current=page]:font-semibold',
                way.className
              )}
            >
              <item.icon size={22} />
              <span>{item.title}</span>
            </Link>
          ))}
        </nav>
      )}
      {/* Out of the way of the controls: the lower corner. A narrow window has
          none: the theme is in Settings > Appearance. */}
      {wide && !tool && (
        <div className="fixed right-4 bottom-4 z-10">
          <ThemeToggle />
        </div>
      )}
    </div>
  );
};

// The pages of the device around one navigation: the overview, the settings,
// the remote screen and the assistant. Only the remote screen takes part in
// the video.
export const Console = () => {
  // Settings can open directly without ever mounting the remote screen.
  useDeviceTime();
  const navigate = useNavigate();
  const tab = useMatch('/settings/:tab')?.params.tab;
  const { pathname } = useLocation();
  useEffect(() => dismissConfirmations, [pathname]);
  const [request, setRequest] = useAtom(settingsRequestAtom);
  const setAtxEnabled = useSetAtom(atxEnabledAtom);
  const setAtxLeds = useSetAtom(atxLedsAtom);
  // A page at work locks the navigation of the settings. Leaving it by a
  // link from elsewhere or by the browser's Back would end what it is doing
  // (an installation whose progress it follows) just the same.
  const [locked, setLocked] = useState(false);
  // A page that serves an image from this computer (From this computer, on
  // the drives' page or over the remote screen) is asked about before a move
  // takes it away; a move that keeps the page is let through.
  const serving = useBrowserImages();
  const blocker = useBlocker(
    ({ currentLocation, nextLocation }) =>
      locked || (serving && currentLocation.pathname !== nextLocation.pathname)
  );
  useEffect(() => {
    if (blocker.state === 'blocked' && locked) blocker.reset();
  }, [blocker, locked]);

  // The capture and ATX states the pages show.
  useEffect(
    () =>
      subscribeLiveStatus((status, startedAt) => {
        adoptLiveCapture(status?.hdmi ?? null, startedAt);
        if (!status || startedAt < atxLocalChange.at) return;
        if (typeof status.atx === 'boolean') setAtxEnabled(status.atx);
        const leds = atxLedsFromStatus(status);
        if (typeof leds === 'boolean') setAtxLeds(leds);
      }),
    [setAtxEnabled, setAtxLeds]
  );

  // A link to a settings page from anywhere (a panel, a notice) opens it as a
  // page here; over the remote screen the same request opens the dialog.
  // While the page is locked the request waits, as it does for the dialog.
  const onScreen = pathname === '/screen';
  useEffect(() => {
    if (!request || locked || onScreen) return;
    setRequest(null);
    navigate(settingsPath(resolveSettingsTab(request)));
  }, [request, locked, onScreen, setRequest, navigate]);

  // A page opened from the overview or the status remembers it, for Back.
  const outside = pathname.startsWith('/settings') ? undefined : pathname;
  const onTab = useCallback(
    (next: string) =>
      navigate(settingsPath(next), outside ? { state: cameFrom(outside) } : undefined),
    [navigate, outside]
  );
  const onClose = useCallback(() => navigate('/overview'), [navigate]);
  const onOpenChat = useCallback(() => navigate('/agent'), [navigate]);
  const onUnavailable = useCallback(() => navigate('/settings', { replace: true }), [navigate]);

  return (
    <>
      <BrowserImageGuard blocker={locked ? undefined : blocker} />
      <UpdateTrialNotification />
      <Settings
        page={{
          tab,
          onTab,
          onClose,
          onOpenChat,
          onUnavailable,
          onLock: setLocked,
          render: (frame) => <Layout frame={frame} tab={tab} />
        }}
      />
    </>
  );
};
