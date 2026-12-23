import { lazy, Suspense, useCallback, useEffect, useRef, useState } from 'react';
import { useAuth } from '@/contexts/auth';
import { Alert, Button, notification, Spin, Splitter } from 'antd';
import { useAtom, useAtomValue, useSetAtom } from 'jotai';
import { createPortal } from 'react-dom';
import { useTranslation } from 'react-i18next';

import { getEncoderState } from '@/api/stream.ts';
import { getInputRegion, getScreen, getVideoCapabilities, setControlRegionMode } from '@/api/vm.ts';
import { adoptLiveCapture } from '@/lib/capture-control.ts';
import { getEncoderCodec, initializeEncoderCodec } from '@/lib/encoder.ts';
import { layer } from '@/lib/layers.ts';
import { refreshLiveStatus, subscribeLiveStatus } from '@/lib/live-status.ts';
import * as storage from '@/lib/localstorage.ts';
import { client } from '@/lib/websocket.ts';
import { agentChatOpenAtom } from '@/jotai/agent.ts';
import { isKeyboardOpenAtom } from '@/jotai/keyboard.ts';
import {
  controlRegionModeAtom,
  inputRegionAtom,
  isHdmiEnabledAtom,
  manualRegionsAtom,
  resolutionAtom,
  selectedManualRegionAtom,
  selectedOriginalResolutionAtom,
  videoModeAtom
} from '@/jotai/screen.ts';
import { usbInputAtom } from '@/jotai/usb-input.ts';
import { useMediaQuery } from '@/hooks/useMediaQuery.ts';
import { useResponsiveDevice } from '@/hooks/useResponsiveDevice.ts';
import { Head } from '@/components/head.tsx';

import { ActionOverlay } from './agent/action-overlay.tsx';
import { BrowserPrinter } from './browser-printer';
import { CaptureStatusOverlay, useCaptureStatus } from './capture-status';
import { CapturePaused } from './capture-status/paused';
import { ComputerFiles } from './computer-files.tsx';
import { ControlNotice } from './control.tsx';
import { Keyboard } from './keyboard';
import { KvmSwitchFrame } from './kvm-switch-frame.tsx';
import { Menu } from './menu';
import { Mouse } from './mouse';
import { Screen } from './screen';
import { AutoRegion } from './screen/auto-region.tsx';
import { getMediaSize, isInputRegionCompatible, isMediaReady } from './screen/geometry.ts';
import { InputRegionOverlay } from './screen/input-region-overlay.tsx';
import { ManualRegion } from './screen/manual-region.tsx';
import { preloadPlayer } from './screen/players.ts';
import { ScreenTextOverlay } from './screen/screen-text-overlay.tsx';
import { UpdateNotification } from './update-notification.tsx';
import { VideoDelay } from './video-delay';
import { VideoRecovery } from './video-recovery.tsx';

const isDirectSupported = () => window.isSecureContext && !!window.VideoDecoder;

function getDefaultVideoMode() {
  return isDirectSupported() ? 'direct' : window.RTCPeerConnection ? 'h264' : 'mjpeg';
}

// The player of a device transport, when this browser plays it.
function deviceVideoMode(transport: unknown) {
  if (transport === 'direct') return isDirectSupported() ? 'direct' : null;
  if (transport === 'webrtc') return window.RTCPeerConnection ? 'h264' : null;
  return transport === 'mjpeg' ? 'mjpeg' : null;
}

function getVideoMode() {
  const defaultVideoMode = getDefaultVideoMode();

  const cookieVideoMode = storage.getVideoMode();
  if (!cookieVideoMode || (cookieVideoMode === 'direct' && !isDirectSupported())) {
    return defaultVideoMode;
  }

  return ['direct', 'h264', 'mjpeg'].includes(cookieVideoMode) ? cookieVideoMode : defaultVideoMode;
}

const powerCycleNoticeKey = 'nanokvm-power-cycle-notice';

// Whether the device refuses MJPEG now (it does at 3840x2160). An unreadable
// answer is not a refusal: the stream decides.
async function isMjpegRefused() {
  try {
    const rsp = await getVideoCapabilities();
    return rsp.code === 0 && rsp.data?.stream?.mjpeg?.available === false;
  } catch {
    return false;
  }
}

const AgentSidebar = lazy(() => import('./agent').then((module) => ({ default: module.Sidebar })));
const VirtualKeyboard = lazy(() =>
  import('./virtual-keyboard').then((module) => ({ default: module.VirtualKeyboard }))
);

const AgentLoading = () => (
  <div className="flex h-full w-full items-center justify-center">
    <Spin size="small" />
  </div>
);

// Retain the keyboard after its first open so its layout state and drawer exit
// animation survive closing.
const LazyVirtualKeyboard = () => {
  const isKeyboardOpen = useAtomValue(isKeyboardOpenAtom);
  const [wanted, setWanted] = useState(isKeyboardOpen);
  if (isKeyboardOpen && !wanted) setWanted(true);

  if (!wanted) return null;
  return (
    <Suspense fallback={null}>
      <VirtualKeyboard />
    </Suspense>
  );
};

export const Desktop = () => {
  const usbInput = useAtomValue(usbInputAtom);
  const setKeyboardOpen = useSetAtom(isKeyboardOpenAtom);
  useEffect(() => {
    if (!usbInput.keyboard) setKeyboardOpen(false);
  }, [usbInput.keyboard, setKeyboardOpen]);
  const { t } = useTranslation();
  const isBigScreen = useMediaQuery('(min-width: 850px)');
  // A phone has the menu as a bar along the bottom, or along the right edge
  // when turned sideways (menu/index.tsx); the screen ends before it.
  const device = useResponsiveDevice();
  // The console fills the window and never scrolls as a page: a drag that
  // ends a scrolling list must not move the page under a phone's address bar.
  useEffect(() => {
    const root = document.documentElement;
    const previous = root.style.overflow;
    root.style.overflow = 'hidden';
    return () => {
      root.style.overflow = previous;
    };
  }, []);
  const phoneBarRoom = device.isMobilePortrait
    ? { paddingBottom: 'calc(56px + env(safe-area-inset-bottom))' }
    : device.isPhoneLandscape
      ? { paddingRight: 'calc(56px + env(safe-area-inset-right))' }
      : undefined;
  // The agent sidebar renders once, into a node of its own that the side
  // panel or the full-screen overlay adopts. Moving between them (a resize
  // across the breakpoint) or the video area remounting (a host resolution
  // change) would otherwise unmount it, which closes its gateway and session.
  const [agentHost] = useState(() => {
    const host = document.createElement('div');
    host.className = 'h-full w-full';
    return host;
  });
  const adoptAgent = useCallback(
    (slot: HTMLDivElement | null) => {
      if (slot && agentHost.parentNode !== slot) slot.appendChild(agentHost);
    },
    [agentHost]
  );
  const [activeVideoMode, setActiveVideoMode] = useState(getVideoMode);
  // An administrator's transport is the device transport: it follows a change
  // made elsewhere (another browser, RustDesk). Other users keep their own
  // choice. Without one, a browser waits for the device transport.
  const role = useAuth().account.role;
  const admin = role === 'admin';
  // A viewer's page sends no input: the server would drop it anyway.
  const canOperate = role !== 'viewer';
  const [videoModeKnown, setVideoModeKnown] = useState(
    () => !admin && storage.getVideoMode() !== null
  );
  useEffect(() => {
    if (videoModeKnown) return;
    let active = true;
    getVideoCapabilities()
      .then((rsp) => {
        const mode = rsp.code === 0 ? deviceVideoMode(rsp.data?.stream?.transport) : null;
        if (!active || !mode) return;
        setActiveVideoMode(mode);
        if (admin) storage.setVideoMode(mode);
      })
      .catch(() => {})
      .finally(() => {
        if (active) setVideoModeKnown(true);
      });
    return () => {
      active = false;
    };
  }, [admin, videoModeKnown]);
  // A Cube or Lite takes a new EDID, such as the RGB range that corrects pale
  // colours, only after a power cycle. The reminder lives in Settings > Video,
  // where only an admin can dismiss it; tell the admin once per tab here.
  const [notifier, notifierHolder] = notification.useNotification();
  useEffect(() => {
    if (!admin) return;
    let active = true;
    getVideoCapabilities()
      .then((rsp) => {
        if (!active || rsp.code !== 0 || !rsp.data?.monitor?.powerCyclePending) return;
        try {
          if (sessionStorage.getItem(powerCycleNoticeKey)) return;
          sessionStorage.setItem(powerCycleNoticeKey, '1');
        } catch {
          // Without session storage the notice shows on every load.
        }
        notifier.warning({
          key: powerCycleNoticeKey,
          message: t('videoSettings.powerCyclePending'),
          description: t('videoSettings.powerCycleNotice'),
          duration: 0
        });
      })
      .catch(() => {});
    return () => {
      active = false;
    };
  }, [admin, notifier, t]);
  const [mjpegRefused, setMjpegRefused] = useState(false);
  const [encoderReady, setEncoderReady] = useState(false);
  const [encoderError, setEncoderError] = useState<string | null>(null);
  const [joinAttempt, setJoinAttempt] = useState(0);
  const joinRetries = useRef(0);
  // Joins again while the device codec is one this browser cannot play and no
  // stream runs: the codec follows the input size, which settles after a change.
  const codecRetries = useRef(0);
  const onEncoderConflict = useCallback((reconfigured = false) => {
    if (reconfigured) joinRetries.current = 0;
    // Handle a simultaneous join between the state read and subscription,
    // without page reloads or an unbounded reconnect loop.
    if (joinRetries.current >= 2) return false;
    joinRetries.current++;
    setEncoderReady(false);
    setJoinAttempt((attempt) => attempt + 1);
    return true;
  }, []);
  const [agentSidebarWidth, setAgentSidebarWidth] = useState(420);
  const { captureStatus, hideVideo } = useCaptureStatus(activeVideoMode);
  const [recovery, setRecovery] = useState({ active: false, retrying: false });
  const captureEnabled = useAtomValue(isHdmiEnabledAtom) && !recovery.active;
  useEffect(() => {
    const refresh = () => void refreshLiveStatus({ force: true });
    const unsubscribe = subscribeLiveStatus((status, startedAt) => {
      adoptLiveCapture(status?.hdmi ?? null, startedAt);
      if (status?.recovery) setRecovery(status.recovery);
    });
    window.addEventListener('focus', refresh);
    return () => {
      unsubscribe();
      window.removeEventListener('focus', refresh);
    };
  }, []);

  const [videoMode, setVideoMode] = useAtom(videoModeAtom);
  const [resolution, setResolution] = useAtom(resolutionAtom);
  const [inputRegion, setInputRegion] = useAtom(inputRegionAtom);
  const [controlRegionMode, setControlRegionModeState] = useAtom(controlRegionModeAtom);
  const setManualRegions = useSetAtom(manualRegionsAtom);
  const setSelectedManualRegion = useSetAtom(selectedManualRegionAtom);
  const setSelectedOriginalResolution = useSetAtom(selectedOriginalResolutionAtom);
  const isAgentChatOpen = useAtomValue(agentChatOpenAtom);

  useEffect(() => {
    if (!videoModeKnown) return;
    let active = true;
    let switching = false;
    setEncoderReady(false);
    setEncoderError(null);
    const join = async () => {
      if (activeVideoMode === 'mjpeg') {
        // Show the video stream for now; the saved choice stays MJPEG.
        const fallback = getDefaultVideoMode();
        if (fallback !== 'mjpeg' && (await isMjpegRefused()) && active) {
          switching = true;
          setMjpegRefused(true);
          setActiveVideoMode(fallback);
        }
        return;
      }
      const rsp = await getEncoderState();
      if (!active) return;
      if (rsp.code !== 0) throw new Error('encoder-state-failed');
      const codec = rsp.data?.active || rsp.data?.selected ? rsp.data.codec : undefined;
      if (codec !== undefined && codec !== 'h264' && codec !== 'h265') {
        throw new Error('encoder-state-failed');
      }
      await initializeEncoderCodec(
        activeVideoMode === 'h264' ? 'webrtc' : 'direct',
        codec,
        rsp.data?.active === true
      );
      codecRetries.current = 0;
    };
    // Fetch the player chunk alongside the encoder state, so that the player
    // mounts together with the input handlers that attach to #screen.
    const playerReady = preloadPlayer(activeVideoMode);
    void join()
      .catch((error: unknown) => {
        if (!active) return;
        const reason = error instanceof Error ? error.message : '';
        if (reason === 'device-codec-unsupported' && codecRetries.current < 3) {
          codecRetries.current++;
          switching = true;
          setTimeout(() => {
            if (active) setJoinAttempt((attempt) => attempt + 1);
          }, 1000);
          return;
        }
        codecRetries.current = 0;
        setEncoderError(
          reason === 'active-codec-unsupported'
            ? 'screen.activeEncoderUnsupported'
            : reason === 'device-codec-unsupported'
              ? 'screen.encoderUnsupported'
              : 'screen.encoderStateFailed'
        );
      })
      .then(() => playerReady)
      .finally(() => {
        if (!active || switching) return;
        setVideoMode(activeVideoMode);
        setEncoderReady(true);
      });
    return () => {
      active = false;
    };
  }, [activeVideoMode, joinAttempt, setVideoMode, videoModeKnown]);

  useEffect(() => {
    client.connect();

    // Monitor timing is device-wide. Opening a tab must never apply its cached
    // resolution to the HDMI source or interrupt another viewer.
    let active = true;

    setResolution(null);
    getScreen()
      .then((rsp) => {
        if (!active) return;
        const res =
          rsp.code === 0
            ? { width: rsp.data.width, height: rsp.data.height }
            : { width: 0, height: 0 };
        setResolution(res);
      })
      .catch(() => {
        if (active) setResolution({ width: 0, height: 0 });
      });
    setInputRegion(null);
    setManualRegions([]);
    setSelectedManualRegion('');
    setSelectedOriginalResolution('');
    setControlRegionModeState('off');

    getInputRegion()
      .then((rsp) => {
        const config = rsp.data;
        const mode = config?.mode || 'off';
        const selectedResolution = config?.selectedResolution || '';
        const regions = config?.regions || [];
        const selectedRegion = config?.selectedRegion || '';
        const selectedManualRegion = regions.find(
          (region) => `${region.width}x${region.height}` === selectedRegion
        );
        setManualRegions(regions);
        setSelectedManualRegion(selectedRegion);
        setSelectedOriginalResolution(selectedResolution);
        setInputRegion(mode === 'manual' && selectedRegion ? selectedManualRegion || null : null);
        setControlRegionModeState(mode);
      })
      .catch(() => {
        setControlRegionModeState('off');
        setInputRegion(null);
        setManualRegions([]);
        setSelectedManualRegion('');
        setSelectedOriginalResolution('');
      });

    return () => {
      active = false;
      client.close();
    };
  }, [
    activeVideoMode,
    setControlRegionModeState,
    setInputRegion,
    setManualRegions,
    setResolution,
    setSelectedManualRegion,
    setSelectedOriginalResolution,
    setVideoMode
  ]);

  useEffect(() => {
    if (!canOperate || controlRegionMode !== 'manual' || !inputRegion) {
      return;
    }

    const screen = document.getElementById('screen');
    if (!screen) {
      return;
    }
    const target = screen;
    const region = inputRegion;

    let cleared = false;
    let validationTimer: ReturnType<typeof setTimeout> | null = null;
    function validateMediaSize() {
      if (cleared) {
        return;
      }

      if (validationTimer !== null) {
        clearTimeout(validationTimer);
      }
      validationTimer = setTimeout(() => {
        const mediaSize = getMediaSize(target, resolution);
        if (!mediaSize || !isMediaReady(target) || isInputRegionCompatible(region, mediaSize)) {
          return;
        }

        cleared = true;
        setControlRegionMode('off')
          .then((rsp) => {
            if (rsp.code === 0) {
              setControlRegionModeState('off');
              setInputRegion(null);
            }
          })
          .catch(() => undefined);
      }, 300);
    }

    validateMediaSize();
    const observer = new MutationObserver(validateMediaSize);
    observer.observe(target, {
      attributes: true,
      attributeFilter: ['data-media-width', 'data-media-height']
    });
    target.addEventListener('load', validateMediaSize);
    target.addEventListener('loadedmetadata', validateMediaSize);
    target.addEventListener('canplay', validateMediaSize);
    target.addEventListener('resize', validateMediaSize);

    return () => {
      observer.disconnect();
      if (validationTimer !== null) {
        clearTimeout(validationTimer);
      }
      target.removeEventListener('load', validateMediaSize);
      target.removeEventListener('loadedmetadata', validateMediaSize);
      target.removeEventListener('canplay', validateMediaSize);
      target.removeEventListener('resize', validateMediaSize);
    };
  }, [
    canOperate,
    controlRegionMode,
    inputRegion,
    resolution,
    setControlRegionModeState,
    setInputRegion,
    videoMode
  ]);

  function handleSplitterResize(sizes: number[]) {
    const nextSidebarWidth = sizes[1];
    if (typeof nextSidebarWidth === 'number' && nextSidebarWidth > 0) {
      setAgentSidebarWidth(nextSidebarWidth);
    }
  }

  return (
    <div
      className="relative box-border h-full w-full overflow-hidden bg-black"
      style={phoneBarRoom}
    >
      <Head title={t('head.desktop')} />
      {notifierHolder}
      {admin && <BrowserPrinter />}

      <UpdateNotification />
      {canOperate && <ControlNotice />}
      {canOperate && <ComputerFiles />}
      {recovery.active && <VideoRecovery retrying={recovery.retrying} />}

      {encoderReady && videoMode && resolution && (
        <div className="relative flex h-full min-h-0 w-full min-w-0">
          <Menu />
          <div className="h-full min-h-0 w-full min-w-0">
            <Splitter
              className="h-full w-full"
              style={{ height: '100%', width: '100%' }}
              onResize={handleSplitterResize}
            >
              <Splitter.Panel min="45%">
                <div className="relative h-full min-h-0 w-full min-w-0 overflow-hidden bg-black">
                  {captureEnabled && !encoderError && (
                    <Screen onEncoderConflict={onEncoderConflict} />
                  )}
                  {captureEnabled && encoderError && (
                    <Alert
                      className="absolute top-6 left-1/2 z-50 w-[min(90%,560px)] -translate-x-1/2"
                      type="warning"
                      showIcon
                      message={t('screen.encoderError')}
                      description={t(encoderError, {
                        codec: getEncoderCodec() === 'h265' ? 'H.265' : 'H.264'
                      })}
                      action={
                        <Button
                          onClick={() => {
                            joinRetries.current = 0;
                            setJoinAttempt((attempt) => attempt + 1);
                          }}
                        >
                          {t('screen.retryJoin')}
                        </Button>
                      }
                    />
                  )}
                  {captureEnabled && mjpegRefused && (
                    <Alert
                      className="absolute top-6 left-1/2 z-50 w-[min(90%,560px)] -translate-x-1/2"
                      type="info"
                      showIcon
                      closable
                      message={t('screen.mjpegFallback')}
                    />
                  )}
                  {/* Cover the retained frame while the connected player waits for HDMI. */}
                  {captureEnabled && hideVideo && (
                    <div
                      aria-hidden="true"
                      className="pointer-events-none absolute inset-0 z-10 bg-black"
                    />
                  )}
                  {captureEnabled && <VideoDelay />}
                  <KvmSwitchFrame />
                  {captureEnabled ? (
                    <CaptureStatusOverlay status={captureStatus} />
                  ) : (
                    <CapturePaused />
                  )}
                </div>
              </Splitter.Panel>
              <Splitter.Panel
                size={isBigScreen && isAgentChatOpen ? agentSidebarWidth : 0}
                min={isBigScreen && isAgentChatOpen ? 340 : 0}
                max="45%"
                resizable={isBigScreen && isAgentChatOpen}
              >
                {isBigScreen && isAgentChatOpen ? (
                  <div ref={adoptAgent} className="h-full w-full" />
                ) : null}
              </Splitter.Panel>
            </Splitter>
          </div>
          {captureEnabled && (
            <>
              <ActionOverlay />
              {canOperate && <AutoRegion />}
              {canOperate && <ManualRegion />}
              <InputRegionOverlay />
              <ScreenTextOverlay />
              {canOperate && <Mouse />}
              {canOperate && usbInput.keyboard && <Keyboard />}
            </>
          )}
        </div>
      )}

      {!isBigScreen && isAgentChatOpen ? (
        <div
          ref={adoptAgent}
          className="bg-panel fixed inset-x-0 top-14 bottom-0 overflow-hidden shadow-2xl"
          style={{
            zIndex: layer.agentPanel,
            ...(device.isMobilePortrait
              ? { top: 0, bottom: 'calc(56px + env(safe-area-inset-bottom))' }
              : device.isPhoneLandscape
                ? { top: 0, right: 'calc(56px + env(safe-area-inset-right))' }
                : undefined)
          }}
        />
      ) : null}
      {/* After both slots: their refs adopt the host before the sidebar's
          layout effects run, so it never measures a detached node. */}
      {isAgentChatOpen &&
        createPortal(
          <Suspense fallback={<AgentLoading />}>
            <AgentSidebar />
          </Suspense>,
          agentHost
        )}

      {canOperate && captureEnabled && usbInput.keyboard && <LazyVirtualKeyboard />}
    </div>
  );
};
