import { useCallback, useEffect, useMemo, useState } from 'react';
import { useAuth } from '@/contexts/auth';
import type { TFunction } from 'i18next';
import { useAtomValue, useSetAtom } from 'jotai';

import type { ScreenStatus } from '@/api/vm';
import { getScreen, getVideoCapabilities } from '@/api/vm';
import { isEncoderCodecSupported, shownEncoderCodec } from '@/lib/encoder';
import * as storage from '@/lib/localstorage';
import { identityKey } from '@/lib/monitor-identity';
import { consoleVideoMode } from '@/lib/video-mode';
import {
  BITRATE_AUTO,
  videoPath,
  type BrowserSupport,
  type DirectCapture,
  type Transport,
  type VideoCapabilities,
  type VideoDraft
} from '@/lib/video-model';
import { pollWhileVisible } from '@/lib/visible-poll.ts';
import { resolutionAtom, streamFpsAtom, videoModeAtom } from '@/jotai/screen';

// "Straight from capture", or "Through the video processor (VPSS): <why>".
export function videoPathText(t: TFunction, path: number | undefined) {
  const where = videoPath(path);
  if (!where) return '';
  return where === 'direct'
    ? t('videoSettings.pathDirect')
    : t('videoSettings.pathVpss', { reason: t(`videoSettings.pathReason.${where}`) });
}

// Shared settings and status returned by GET /api/vm/screen.

const transportOf = (mode: string): Transport =>
  mode === 'h264' ? 'webrtc' : mode === 'mjpeg' ? 'mjpeg' : 'direct';

// The codecs that "straight from capture" applies to on this device.
function directCaptureOf(status: ScreenStatus): DirectCapture {
  return { h264: status.viDirectH264Supported === true, h265: status.hevcDirectSupported === true };
}

function savedDraft(
  status: ScreenStatus,
  caps: VideoCapabilities,
  mode: string,
  browser?: BrowserSupport
): VideoDraft {
  const transport = transportOf(mode);
  const h265 = transport === 'webrtc' ? browser?.webrtcH265 : browser?.directH265;
  return {
    monitor: status.monitor,
    portrait: status.portrait ? status.portraitResolution : 0,
    height: status.height,
    fps: status.fps,
    transport,
    codec: shownEncoderCodec(status.codec, h265, transport === 'direct'),
    bitRate: status.bitRateAuto ? BITRATE_AUTO : status.bitRate,
    quality: status.quality,
    mjpegChroma: status.mjpegChroma === 422 ? 422 : 420,
    hevcDirect:
      status.hevcDirectSupported || status.viDirectH264Supported === true
        ? status.hevcDirect !== 0
        : null,
    directPlayback: storage.getDirectPlayback(),
    frameDetect: status.frameDetect === true,
    identity: identityKey(caps.monitor.identity)
  };
}

let browserSupport: Promise<BrowserSupport> | undefined;

// What this browser plays; probed once per page.
function probeBrowserSupport() {
  return (browserSupport ??= (async () => ({
    direct: window.isSecureContext && !!window.VideoDecoder,
    webrtc: !!window.RTCPeerConnection,
    directH265: await isEncoderCodecSupported('direct', 'h265'),
    webrtcH265: await isEncoderCodecSupported('webrtc', 'h265')
  }))());
}

// Device status, capabilities and the saved draft, refreshed while visible.
export function useVideoSettings(pollMs = 3000) {
  const { account } = useAuth();
  const admin = account.role === 'admin';
  // Empty until the remote console was opened in this tab.
  const playerMode = useAtomValue(videoModeAtom);
  const [status, setStatus] = useState<ScreenStatus>();
  const [caps, setCaps] = useState<VideoCapabilities>();
  const [browser, setBrowser] = useState<BrowserSupport>();
  const [failed, setFailed] = useState(false);

  const refresh = useCallback(async () => {
    try {
      const [screen, capabilities] = await Promise.all([getScreen(), getVideoCapabilities()]);
      if (screen.code !== 0) throw new Error(screen.msg);
      if (capabilities.code !== 0) throw new Error(capabilities.msg);
      setStatus(screen.data);
      setCaps(capabilities.data);
      setFailed(false);
    } catch {
      setFailed(true);
    }
  }, []);

  useEffect(() => {
    let active = true;
    void probeBrowserSupport().then((support) => {
      if (active) setBrowser(support);
    });
    void refresh();
    const stop = pollMs > 0 ? pollWhileVisible(() => void refresh(), pollMs) : () => {};
    return () => {
      active = false;
      stop();
    };
  }, [refresh, pollMs]);

  const saved = useMemo(
    () =>
      status && caps
        ? savedDraft(
            status,
            caps,
            playerMode || consoleVideoMode(caps.stream.transport, admin),
            browser
          )
        : undefined,
    [status, caps, playerMode, admin, browser]
  );
  const directCapture = useMemo(() => (status ? directCaptureOf(status) : undefined), [status]);
  return {
    admin,
    status,
    caps,
    browser,
    saved,
    directCapture,
    failed,
    refresh
  };
}

// Publish applied shared settings to the page: mouse mapping follows the
// stream resolution, and the recorder follows the frame rate.
export function useSyncStreamAtoms() {
  const setResolution = useSetAtom(resolutionAtom);
  const setFps = useSetAtom(streamFpsAtom);
  return useCallback(
    (draft: VideoDraft, caps: VideoCapabilities) => {
      const width = caps.stream.limits.find((l) => l.height === draft.height)?.width ?? 0;
      setResolution({ width, height: draft.height });
      setFps(draft.fps);
    },
    [setResolution, setFps]
  );
}
