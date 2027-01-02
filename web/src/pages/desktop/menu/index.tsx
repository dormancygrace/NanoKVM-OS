import { lazy, Suspense, useCallback, useEffect, useRef, useState, type ReactNode } from 'react';
import { useAuth } from '@/contexts/auth.ts';
import { Button, Divider } from 'antd';
import clsx from 'clsx';
import { useAtom, useAtomValue, useSetAtom } from 'jotai';
import { ChevronDownIcon, EllipsisIcon, GripVerticalIcon } from 'lucide-react';
import { createPortal } from 'react-dom';
import Draggable, { DraggableData, DraggableEvent } from 'react-draggable';
import { useTranslation } from 'react-i18next';

import { getRuntimeStatus } from '@/api/agent.ts';
import { atxLedsFromStatus } from '@/lib/atx.ts';
import { subscribeLiveStatus } from '@/lib/live-status.ts';
import { isPrimaryMenuItem } from '@/lib/menu-presets.ts';
import { pollWhileVisible } from '@/lib/visible-poll.ts';
import { agentChatOpenAtom, agentRuntimeStatusAtom } from '@/jotai/agent.ts';
import { atxEnabledAtom, atxLedsAtom, atxLocalChange } from '@/jotai/atx.ts';
import { isKeyboardOpenAtom } from '@/jotai/keyboard.ts';
import { isHdmiEnabledAtom, screenRecordingAtom } from '@/jotai/screen.ts';
import {
  hostLedStatusVisibleAtom,
  keyboardLedStatusVisibleAtom,
  menuCloseSignalAtom,
  menuDisabledItemsAtom,
  menuPresetAtom
} from '@/jotai/settings.ts';
import { useComputerAgent } from '@/hooks/useComputerAgent.ts';
import { useMenuBounds } from '@/hooks/useMenuBounds.ts';
import { useMenuDock } from '@/hooks/useMenuDock.ts';
import { useMenuVisibility } from '@/hooks/useMenuVisibility.ts';
import { useResponsiveDevice } from '@/hooks/useResponsiveDevice.ts';
import { useUsbAudio } from '@/hooks/useUsbAudio.ts';
import { useUsbInput } from '@/hooks/useUsbInput.ts';
import { useUsbMicrophone } from '@/hooks/useUsbMicrophone.ts';
import { useUsbWebcam } from '@/hooks/useUsbWebcam.ts';
import { MobileMenuItemProvider } from '@/components/menu-item.tsx';
import { MenuTooltip } from '@/components/menu-tooltip.tsx';
import { ThemeToggle } from '@/components/theme-toggle.tsx';

import { Control } from '../control.tsx';
import { HostLedStatus } from '../host-led-status';
import { KeyboardLedStatus } from '../keyboard-led-status';
import { SoundMenu } from './audio';
import { Computer } from './computer.tsx';
import { Fullscreen } from './fullscreen';
import { Keyboard } from './keyboard';
import { CtrlAltDel } from './keyboard/ctrl-alt-del.tsx';
import { KvmChannels } from './kvm-channels.tsx';
import { Mouse } from './mouse';
import { Collapse, Expand } from './operations';
import { OverviewLink } from './overview.tsx';
import { Power } from './power';
import { Recorder } from './recorder';
import { Screen } from './screen';
import { Screenshot } from './screenshot';
import { Settings } from './settings';
import { Wol } from './wol';

// Admin-only items come from one lazily loaded chunk (see admin-items.ts).
const loadAdminItems = () => import('./admin-items.ts');
const Image = lazy(() => loadAdminItems().then((module) => ({ default: module.Image })));
const Agent = lazy(() => loadAdminItems().then((module) => ({ default: module.Agent })));
const ComputerLog = lazy(() =>
  loadAdminItems().then((module) => ({ default: module.ComputerLog }))
);
const Script = lazy(() => loadAdminItems().then((module) => ({ default: module.Script })));
const ScreenText = lazy(() => loadAdminItems().then((module) => ({ default: module.ScreenText })));
const Terminal = lazy(() => loadAdminItems().then((module) => ({ default: module.Terminal })));
const UsbMenu = lazy(() => loadAdminItems().then((module) => ({ default: module.UsbMenu })));

// Keeps a lazy toolbar item's slot while its chunk loads, so the bar
// does not shift. Image renders nothing until the virtual disk state is known,
// so its placeholder is empty as well.
const ToolbarSlot = () => <div className="size-9" aria-hidden="true" />;
function lazyItem(key: string, item: ReactNode, placeholder: ReactNode = <ToolbarSlot />) {
  return (
    <Suspense key={key} fallback={placeholder}>
      {item}
    </Suspense>
  );
}

const mobileMenuPopoverClassName = 'nanokvm-mobile-menu-popover';

// desktop: the floating bar; bottom and side: a phone's bar, held upright or
// turned sideways.
type MenuVariant = 'desktop' | 'bottom' | 'side';

export const Menu = () => {
  const audio = useUsbAudio();
  const usbInput = useUsbInput();
  const computer = useComputerAgent();
  const { t } = useTranslation();
  const nodeRef = useRef<HTMLDivElement | null>(null);
  const floatingRef = useRef<HTMLDivElement | null>(null);
  const rowRef = useRef<HTMLDivElement | null>(null);
  const railRef = useRef<HTMLDivElement | null>(null);
  const { account } = useAuth();
  const isAdmin = account.role === 'admin';
  // A viewer watches: no keyboard, mouse, power or Wake-on-LAN (the server refuses them too).
  const canOperate = account.role !== 'viewer';
  const webcam = useUsbWebcam(isAdmin);
  const microphone = useUsbMicrophone(isAdmin, webcam.wanted);
  const agentStatus = useAtomValue(agentRuntimeStatusAtom);
  const setAgentStatus = useSetAtom(agentRuntimeStatusAtom);
  const setAgentOpen = useSetAtom(agentChatOpenAtom);
  useEffect(() => {
    if (!isAdmin) return;
    let active = true;
    let pending = false;
    const refresh = async () => {
      if (pending) return;
      pending = true;
      try {
        const response = await getRuntimeStatus();
        if (active && response.code === 0) setAgentStatus(response.data);
      } catch {
        /* Keep the last known state through brief disconnects. */
      } finally {
        pending = false;
      }
    };
    void refresh();
    const stop = pollWhileVisible(() => void refresh(), 30000);
    return () => {
      active = false;
      stop();
    };
  }, [isAdmin, setAgentStatus]);
  useEffect(() => {
    if (agentStatus?.installed === false) setAgentOpen(false);
  }, [agentStatus?.installed, setAgentOpen]);
  const captureEnabled = useAtomValue(isHdmiEnabledAtom);
  const isKeyboardOpen = useAtomValue(isKeyboardOpenAtom);

  const menuDisabledItems = useAtomValue(menuDisabledItemsAtom);
  const menuPreset = useAtomValue(menuPresetAtom);
  // A recording that runs keeps its button on the bar, whatever the preset.
  const recording = useAtomValue(screenRecordingAtom);
  // the buttons the preset keeps off the bar are shown
  const [moreOpen, setMoreOpen] = useState(false);
  // The power button needs the host's buttons on, the host's LED panel its
  // LEDs (Computer > Power). The shared live status follows a change made in
  // another tab or by another admin, and a request that failed is simply
  // answered by the next one.
  const [atxEnabled, setAtxEnabled] = useAtom(atxEnabledAtom);
  const [atxLeds, setAtxLeds] = useAtom(atxLedsAtom);
  useEffect(
    () =>
      subscribeLiveStatus((status, startedAt) => {
        if (!status || startedAt < atxLocalChange.at) return;
        if (typeof status.atx === 'boolean') setAtxEnabled(status.atx);
        const leds = atxLedsFromStatus(status);
        if (typeof leds === 'boolean') setAtxLeds(leds);
      }),
    [setAtxEnabled, setAtxLeds]
  );
  const menuCloseSignal = useAtomValue(menuCloseSignalAtom);
  const isKeyboardLedStatusVisible = useAtomValue(keyboardLedStatusVisibleAtom);
  const isHostLedStatusVisible = useAtomValue(hostLedStatusVisibleAtom);
  const [dismissMenuKey, setDismissMenuKey] = useState(0);

  const responsiveDevice = useResponsiveDevice();
  const phoneBar: MenuVariant | null = responsiveDevice.isMobilePortrait
    ? 'bottom'
    : responsiveDevice.isPhoneLandscape
      ? 'side'
      : null;
  const isMobileRailActive = phoneBar !== null;
  const { docked, host, revealEnd } = useMenuDock(
    rowRef,
    railRef,
    floatingRef,
    !isMobileRailActive
  );
  const {
    isInitialized,
    isMenuExpanded: isMenuUnfolded,
    isMenuHidden: isMenuTimedOut,
    handleHovered,
    handleMoved,
    setIsMenuExpanded
  } = useMenuVisibility(docked);
  // In the title the bar covers nothing and is always there.
  const isMenuExpanded = docked || isMenuUnfolded;
  const isMenuHidden = !docked && isMenuTimedOut;
  const menuBounds = useMenuBounds(nodeRef, isMenuExpanded, !isMobileRailActive && !docked);
  const isTouchLandscapeMenu =
    responsiveDevice.isTouchLikeDevice && responsiveDevice.isLandscapeViewport;
  const showKeyboardLedStatus = usbInput.keyboard && isKeyboardLedStatusVisible;
  // The host's LEDs come from the ATX header.
  const showHostLedStatus = atxLeds && isHostLedStatusVisible;
  // The two panels sit on opposite sides of the menu, at the ends of the
  // phone's bottom bar too.

  const dockedRef = useRef(docked);
  dockedRef.current = docked;
  useEffect(() => {
    if (menuCloseSignal > 0 && !dockedRef.current) {
      setIsMenuExpanded(false);
    }
  }, [menuCloseSignal, setIsMenuExpanded]);

  // Where the bar was dragged to, kept within the frame: when the frame gets
  // smaller (the navigation beside it unfolds), the bar comes back in with
  // its grab handle.
  const [dragged, setDragged] = useState({ x: 0, y: 0 });
  const position = docked
    ? { x: 0, y: 0 }
    : {
        x: Math.min(
          Math.max(dragged.x, menuBounds.left),
          Math.max(menuBounds.left, menuBounds.right)
        ),
        y: Math.min(
          Math.max(dragged.y, menuBounds.top),
          Math.max(menuBounds.top, menuBounds.bottom)
        )
      };

  function onDrag(_e: DraggableEvent, data: DraggableData) {
    setDragged({ x: data.x, y: data.y });
  }

  function onDragStop(_e: DraggableEvent, data: DraggableData) {
    setDragged({ x: data.x, y: data.y });
    if (data.x === 0 && data.y === 0) return;
    handleMoved();
  }

  const dismissMenus = useCallback(() => {
    setDismissMenuKey((key) => key + 1);
  }, []);

  useEffect(() => {
    if (!isMenuExpanded || isMenuHidden) dismissMenus();
  }, [isMenuExpanded, isMenuHidden, dismissMenus]);

  // An open menu does not follow the bar to its other place.
  const wasDocked = useRef(docked);
  useEffect(() => {
    if (wasDocked.current === docked) return;
    wasDocked.current = docked;
    dismissMenus();
  }, [docked, dismissMenus]);

  useEffect(() => {
    if (docked && moreOpen) revealEnd();
  }, [docked, moreOpen, revealEnd]);

  function onMenuDragStart() {
    dismissMenus();
  }

  function isEnabled(item: string) {
    return !menuDisabledItems.includes(item);
  }

  function renderDivider(variant: MenuVariant, key: string) {
    if (variant === 'bottom') {
      return <div key={key} className="mx-1 h-6 w-px shrink-0 bg-neutral-600/60" />;
    }
    if (variant === 'side') {
      return <div key={key} className="my-1 h-px w-6 shrink-0 bg-neutral-600/60" />;
    }

    return <Divider key={key} type="vertical" />;
  }

  function renderMenuItems(variant: MenuVariant): ReactNode[] {
    const items: ReactNode[] = [];
    const tooltipPlacement = variant === 'bottom' ? 'top' : variant === 'side' ? 'left' : 'bottom';

    // Only join non-empty groups, including when appearance settings hide tools.
    // quiet: the item may show nothing (no placeholder either), so it takes
    // no divider of its own.
    type Entry = { key: string; node: ReactNode; quiet?: boolean };
    const item = (key: string, node: ReactNode): Entry => ({ key, node });
    const lazy = (key: string, node: ReactNode, placeholder?: ReactNode): Entry => ({
      key,
      node: lazyItem(key, node, placeholder),
      quiet: placeholder === null
    });
    const groups: Entry[][] = [
      [
        item('screen', <Screen key="screen" />),
        item('screenshot', <Screenshot key="screenshot" />),
        ...(isAdmin ? [lazy('screen-text', <ScreenText />, null)] : []),
        ...(isEnabled('recorder') ? [item('recorder', <Recorder key="recorder" />)] : [])
      ],
      // The sound of the computer and the webcam it is given: one button.
      [
        ...(audio.usb || audio.hasHdmi || (isAdmin && webcam.available)
          ? [
              item(
                'audio',
                <SoundMenu
                  key="audio"
                  audio={audio}
                  camera={isAdmin ? { webcam, microphone } : undefined}
                />
              )
            ]
          : [])
      ],
      [
        ...(canOperate && usbInput.available ? [item('control', <Control key="control" />)] : []),
        ...(canOperate && captureEnabled && usbInput.keyboard && isEnabled('keyboard')
          ? [
              item(
                'keyboard',
                <Keyboard key="keyboard" quickAccess={responsiveDevice.isTouchLikeDevice} />
              )
            ]
          : []),
        ...(canOperate && captureEnabled && usbInput.keyboard && isEnabled('ctrl-alt-del')
          ? [item('ctrl-alt-del', <CtrlAltDel key="ctrl-alt-del" />)]
          : []),
        ...(canOperate &&
        captureEnabled &&
        (usbInput.absolute || usbInput.relative) &&
        isEnabled('mouse')
          ? [item('mouse', <Mouse key="mouse" />)]
          : []),
        // What the program on the computer adds, while it is connected.
        ...(canOperate && computer.connected && isEnabled('computer')
          ? [item('computer', <Computer key="computer" agent={computer} />)]
          : [])
      ],
      isAdmin
        ? [
            lazy('usb', <UsbMenu />),
            ...(isEnabled('image')
              ? [lazy('image', <Image tooltipPlacement={tooltipPlacement} />, null)]
              : [])
          ]
        : [],
      isAdmin
        ? [
            ...(isEnabled('terminal') ? [lazy('terminal', <Terminal />)] : []),
            ...(isEnabled('computer-log') ? [lazy('computer-log', <ComputerLog />, null)] : []),
            ...(isEnabled('script') ? [lazy('script', <Script />)] : []),
            ...(agentStatus?.installed === true && isEnabled('picoclaw')
              ? [lazy('picoclaw', <Agent tooltipPlacement={tooltipPlacement} />)]
              : [])
          ]
        : [],
      [
        ...(canOperate && isEnabled('wol') ? [item('wol', <Wol key="wol" />)] : []),
        ...(canOperate && atxEnabled && isEnabled('power')
          ? [item('power', <Power key="power" vertical={variant === 'side'} />)]
          : [])
      ],
      isEnabled('theme') ? [item('theme', <ThemeToggle key="theme" bar />)] : []
    ];
    // A phone's bar ends with what the desktop bar has beside its items.
    const tail: ReactNode[] =
      variant !== 'desktop'
        ? [<Settings key="settings" tooltipPlacement={tooltipPlacement} />]
        : [];

    // The preset keeps some buttons on the bar; the More button shows the
    // rest. A recording, a browser ISO or an open dialog belongs to its
    // button, so no button is unmounted by any of this: every one is a keyed
    // slot of the one list, whatever the preset, and a preset or the More
    // button only moves the slot along the list and shows or hides it.
    const slot = (entry: Entry, shown: boolean) => (
      <div key={`slot-${entry.key}`} className={shown ? 'flex shrink-0 items-center' : 'hidden'}>
        {entry.node}
      </div>
    );
    const joined = (prefix: string, primary: boolean, shown: boolean) => {
      const nodes: ReactNode[] = [];
      groups
        .map((group) =>
          group.filter(
            (entry) =>
              (isPrimaryMenuItem(menuPreset, entry.key) ||
                (entry.key === 'recorder' && recording)) === primary
          )
        )
        .filter((group) => group.length > 0)
        .forEach((group, index) => {
          if (shown && index > 0 && !group.every((entry) => entry.quiet))
            nodes.push(renderDivider(variant, `${prefix}-${index}`));
          nodes.push(...group.map((entry) => slot(entry, shown)));
        });
      return nodes;
    };
    const primary = joined('divider-group', true, true);
    const more = joined('divider-more', false, moreOpen);
    items.push(...primary);
    if (more.length > 0) {
      const label = t(moreOpen ? 'menu.less' : 'menu.more');
      if (primary.length > 0) items.push(renderDivider(variant, 'divider-more-button'));
      items.push(
        <MenuTooltip key="more-button" title={label} placement={tooltipPlacement}>
          <span data-more-button className="flex shrink-0">
            <Button
              type="text"
              aria-label={label}
              aria-expanded={moreOpen}
              className={clsx(
                'flex! h-[30px]! w-[30px]! min-w-[30px]! items-center! justify-center! !p-0 [&_.ant-btn-icon]:flex! [&_.ant-btn-icon]:items-center! [&_svg]:block',
                moreOpen ? '!text-info' : 'hover:!text-fg-strong !text-neutral-300'
              )}
              onClick={() => setMoreOpen((open) => !open)}
              icon={<EllipsisIcon size={19} strokeWidth={1.7} />}
            />
          </span>
        </MenuTooltip>,
        ...more
      );
    }
    if (tail.length > 0) {
      if (items.length > 0) items.push(renderDivider(variant, 'divider-tail'));
      items.push(...tail);
    }
    // Pointer preferences must still initialize when its toolbar button is hidden.
    if (
      canOperate &&
      captureEnabled &&
      (!isEnabled('mouse') || !(usbInput.absolute || usbInput.relative))
    )
      items.push(<Mouse key="mouse" hidden />);
    return items;
  }

  if (phoneBar) {
    // A phone: the bar along the bottom edge when held upright, along the
    // right edge when turned sideways, where the picture is limited by the
    // height and loses nothing to it. The console page leaves the bar its room
    // below or beside the picture, and the bar stands in that room, not at the
    // window's edge: a tablet held upright has the navigation beside the page.
    // Its menus open towards the screen.
    const side = phoneBar === 'side';
    return (
      <div
        className={clsx(
          'absolute transition-opacity duration-300',
          side ? 'inset-y-0 left-full' : 'inset-x-0 top-full'
        )}
        style={{
          zIndex: isKeyboardOpen ? 998 : 1000,
          opacity: isInitialized ? 1 : 0,
          ...(side
            ? { paddingRight: 'env(safe-area-inset-right)' }
            : { paddingBottom: 'env(safe-area-inset-bottom)' })
        }}
      >
        <MobileMenuItemProvider
          mobilePlacement={side ? 'right' : 'bottom'}
          mobilePopoverClassName={mobileMenuPopoverClassName}
          dismissMenuKey={dismissMenuKey}
          onRequestMobileMenuDismiss={dismissMenus}
        >
          <div
            className={clsx(
              'nanokvm-touch-toolbar nanokvm-phone-bar border-line box-border flex gap-1 bg-neutral-900',
              side
                ? 'h-full w-14 flex-col items-center border-l py-1.5'
                : 'h-14 items-center border-t px-1.5'
            )}
          >
            {showKeyboardLedStatus && (
              <div className={clsx('flex shrink-0', side ? 'h-12' : 'h-9')}>
                <KeyboardLedStatus />
              </div>
            )}
            <OverviewLink />
            {/* The items scroll when they do not fit; all of them stay mounted:
                a browser ISO, a recording or an open dialog belongs to its
                item. */}
            <div
              className={clsx(
                'flex flex-1 [scrollbar-width:none] items-center overscroll-contain *:shrink-0 [&::-webkit-scrollbar]:hidden',
                side
                  ? 'min-h-0 flex-col overflow-x-hidden overflow-y-auto'
                  : 'min-w-0 overflow-x-auto overflow-y-hidden'
              )}
            >
              {renderMenuItems(phoneBar)}
              {canOperate && <KvmChannels vertical={side} />}
            </div>
            {showHostLedStatus && (
              <div className={clsx('flex shrink-0', side ? 'h-12' : 'h-9')}>
                <HostLedStatus />
              </div>
            )}
          </div>
        </MobileMenuItemProvider>
      </div>
    );
  }

  const bar = (
    <Draggable
      nodeRef={nodeRef}
      disabled={docked}
      bounds={menuBounds}
      position={position}
      handle="strong"
      onStart={onMenuDragStart}
      onDrag={onDrag}
      onStop={onDragStop}
    >
      <div
        ref={nodeRef}
        data-docked={docked || undefined}
        className={clsx(
          'pointer-events-none z-1000 transition-opacity duration-300',
          docked
            ? 'relative min-w-0'
            : // Placed in the frame of the remote screen (pages/desktop): the
              // window, or the page's place beside the navigation.
              'absolute top-[10px] left-1/2 w-max max-w-[calc(100%-16px)]',
          isInitialized ? 'opacity-100' : 'opacity-0'
        )}
      >
        <div
          className={clsx('relative', !docked && '-translate-x-1/2')}
          onMouseEnter={() => handleHovered(true)}
          onMouseLeave={() => handleHovered(false)}
          onFocus={() => handleHovered(true)}
          onBlur={() => handleHovered(false)}
        >
          {isMenuExpanded && (
            <Button
              type="text"
              aria-label={t('menu.expand')}
              className={clsx(
                'absolute z-10 !p-0 transition-all duration-300',
                isTouchLandscapeMenu
                  ? 'text-fg top-0 left-1/2 flex! !h-10 !w-16 !min-w-16 -translate-x-1/2 items-center! justify-center! !rounded-b !bg-neutral-800/80 shadow-lg shadow-black/30 backdrop-blur'
                  : 'top-[-10px] left-0 h-[54px]! w-full! bg-transparent!',
                isMenuHidden ? 'pointer-events-auto opacity-100' : 'pointer-events-none opacity-0'
              )}
              onPointerDown={(event) => {
                handleHovered(true);
                event.currentTarget.setPointerCapture(event.pointerId);
              }}
              onPointerUp={(event) => {
                handleHovered(false);
                if (event.currentTarget.hasPointerCapture(event.pointerId)) {
                  event.currentTarget.releasePointerCapture(event.pointerId);
                }
              }}
              onPointerCancel={(event) => {
                handleHovered(false);
                if (event.currentTarget.hasPointerCapture(event.pointerId)) {
                  event.currentTarget.releasePointerCapture(event.pointerId);
                }
              }}
            >
              {isTouchLandscapeMenu && <ChevronDownIcon size={16} aria-hidden="true" />}
            </Button>
          )}

          <div ref={rowRef} className="sticky top-[10px] flex w-full justify-center">
            {isMenuExpanded && showKeyboardLedStatus && !isTouchLandscapeMenu && (
              <div
                className={clsx(
                  'mr-1.5 flex h-11 shrink-0 transition-all duration-300',
                  isMenuHidden ? 'pointer-events-none opacity-0' : 'pointer-events-auto opacity-100'
                )}
              >
                <KeyboardLedStatus size="roomy" />
              </div>
            )}
            <div
              className={clsx(
                'nanokvm-console-bar pointer-events-auto min-w-0 items-center rounded-[14px] border pr-1.5 pl-1',
                docked
                  ? 'border-transparent'
                  : 'border-line bg-neutral-900/90 shadow-lg shadow-black/30 backdrop-blur transition-all duration-300',
                isTouchLandscapeMenu ? 'nanokvm-touch-toolbar h-[44px]' : 'h-11',
                isMenuExpanded ? 'flex' : 'hidden',
                isMenuHidden ? 'translate-y-[-110%] opacity-80' : 'translate-y-0 opacity-100'
              )}
            >
              <strong data-floating-only className={docked ? 'hidden' : 'shrink-0'}>
                <div className="text-fg-muted flex h-9 cursor-move items-center justify-center px-1 select-none">
                  <GripVerticalIcon size={18} />
                </div>
              </strong>
              {isMenuExpanded && showKeyboardLedStatus && isTouchLandscapeMenu && (
                <div className="ml-1 flex h-7 shrink-0">
                  <KeyboardLedStatus />
                </div>
              )}
              {/* The navigation beside the page and the buttons of its title
                  do what these do. */}
              <div data-floating-only className={docked ? 'hidden' : 'flex shrink-0 items-center'}>
                <OverviewLink />
                <Divider type="vertical" className="shrink-0" />
              </div>

              <MobileMenuItemProvider dismissMenuKey={dismissMenuKey}>
                <div
                  ref={railRef}
                  className="nanokvm-mobile-menu-rail flex min-w-0 items-center overflow-x-auto *:shrink-0"
                >
                  {renderMenuItems('desktop')}
                </div>
                {canOperate && <KvmChannels />}
                <Divider type="vertical" className="shrink-0" />
                <Settings />
                <div
                  data-floating-only
                  className={docked ? 'hidden' : 'flex shrink-0 items-center'}
                >
                  {isEnabled('fullscreen') && <Fullscreen />}
                  {isEnabled('collapse') && <Collapse toggleMenu={setIsMenuExpanded} />}
                </div>
              </MobileMenuItemProvider>
              {/* The touch toolbar takes the whole width: the panels are inside it, at its ends. */}
              {isMenuExpanded && showHostLedStatus && isTouchLandscapeMenu && (
                <>
                  <Divider type="vertical" className="shrink-0" />
                  <div className="flex h-7 shrink-0">
                    <HostLedStatus />
                  </div>
                </>
              )}
            </div>
            {isMenuExpanded && showHostLedStatus && !isTouchLandscapeMenu && (
              <div
                className={clsx(
                  'ml-1.5 flex h-11 shrink-0 transition-all duration-300',
                  isMenuHidden ? 'pointer-events-none opacity-0' : 'pointer-events-auto opacity-100'
                )}
              >
                <HostLedStatus size="roomy" />
              </div>
            )}
          </div>

          {!isMenuExpanded && (
            <div
              className={clsx(
                'pointer-events-auto inline-flex w-max',
                isTouchLandscapeMenu && 'nanokvm-touch-toolbar'
              )}
            >
              <Expand toggleMenu={setIsMenuExpanded} />
            </div>
          )}
        </div>
      </div>
    </Draggable>
  );

  return (
    <>
      <div ref={floatingRef} className="contents" />
      {createPortal(bar, host)}
    </>
  );
};
