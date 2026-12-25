import { useEffect, useRef, useState } from 'react';
import { Button } from 'antd';
import clsx from 'clsx';
import { useAtomValue } from 'jotai';
import { MonitorIcon, TriangleAlertIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';
import { Link } from 'react-router-dom';

import type { KvmSwitchStatus } from '@/api/kvm-switch.ts';
import { getScreenPreview, type ScreenPreview as Preview } from '@/api/vm.ts';
import { colorOf, manualChangeText, shownChannel, useKvmSwitch } from '@/lib/kvm-switch.ts';
import { pollWhileVisible } from '@/lib/visible-poll.ts';
import { captureOffAtom, captureReadyAtom, isHdmiEnabledAtom } from '@/jotai/screen.ts';
import { useConsoleLink } from '@/hooks/useOpenConsole.ts';
import { KvmChannelBadge } from '@/components/kvm-channel-badge.tsx';
import { Panel } from '@/components/ui/settings.tsx';

// The device takes a new picture at most this often; asking sooner returns
// the same one.
const interval = 5000;
const soon = 1500;

// The host screen as a small still picture. A click opens the remote screen
// with its controls, in a window of its own; the picture itself starts no video session. With the
// capture off there is no screen to show, and no panel: the capture is
// switched on the status page and in the video settings. Nor is there one
// while the device has not answered yet and the capture was off the last
// time: it would show for a second and go.
export const ScreenPreview = ({ className }: { className?: string }) => {
  const { status: kvm } = useKvmSwitch();
  const channel = kvm?.enabled ? shownChannel(kvm) : 0;
  // A pending reply and the last good picture both belong to the previous channel.
  return <ChannelPreview key={channel} channel={channel} kvm={kvm} className={className} />;
};

type ChannelPreviewProps = {
  channel: number;
  kvm?: KvmSwitchStatus;
  className?: string;
};

const ChannelPreview = ({ channel, kvm, className }: ChannelPreviewProps) => {
  const { t } = useTranslation();
  const tr = (key: string) => t(`overview.screen.${key}`);
  const enabled = useAtomValue(isHdmiEnabledAtom);
  const ready = useAtomValue(captureReadyAtom);
  const off = useAtomValue(captureOffAtom);
  const [preview, setPreview] = useState<Preview>();
  // the last request for a picture failed: the one shown may be out of date
  const [stale, setStale] = useState(false);
  useEffect(() => {
    if (!ready || !enabled) {
      setPreview(undefined);
      setStale(false);
      return;
    }
    let active = true;
    let retry: number | undefined;
    // Requests in a row that brought no new picture.
    let missed = 0;
    let pending = false;
    // Only a visible page asks: a picture wakes the capture. The poll below
    // asks again when the page becomes visible.
    const read = () => {
      window.clearTimeout(retry);
      if (document.hidden || pending) return;
      pending = true;
      getScreenPreview()
        .then((next) => {
          if (!active) return;
          if (!next) {
            setStale(true);
            return;
          }
          if (next.state === 'unavailable') {
            // No new picture this time (next to a video session the device tries once): the last one stays,
            // marked when the next try brings none either.
            missed++;
            setPreview((last) => (last?.state === 'ok' ? last : next));
            setStale(missed > 1);
          } else {
            missed = 0;
            setStale(false);
            setPreview(next);
          }
          // no picture yet (the capture was just switched on): ask again soon
          if (next.state !== 'ok') {
            retry = window.setTimeout(read, soon);
          }
        })
        .catch(() => {
          if (active) setStale(true);
        })
        .finally(() => {
          pending = false;
        });
    };
    read();
    const stop = pollWhileVisible(read, interval);
    return () => {
      active = false;
      window.clearTimeout(retry);
      stop();
    };
  }, [ready, enabled]);

  // The picture's address for the page; given back when the next one comes
  // or the panel goes.
  const blob = preview?.state === 'ok' ? preview.picture : undefined;
  const [address, setAddress] = useState<string>();
  useEffect(() => {
    if (!blob) {
      setAddress(undefined);
      return;
    }
    const url = URL.createObjectURL(blob);
    setAddress(url);
    return () => URL.revokeObjectURL(url);
  }, [blob]);

  const picture = preview?.state === 'ok' && address;
  const image = useRef<HTMLImageElement>(null);
  const openConsole = useConsoleLink(() =>
    image.current
      ? { width: image.current.naturalWidth, height: image.current.naturalHeight }
      : undefined
  );
  const state = !ready
    ? t('capture.checking')
    : !preview
      ? tr(stale ? 'unavailable' : 'loading')
      : preview.state === 'ok'
        ? ''
        : tr(preview.state === 'no-signal' ? 'noSignal' : 'unavailable');

  if (off) return null;

  return (
    <Panel className={clsx('flex flex-col gap-3', className)}>
      <div className="flex items-center justify-between gap-2">
        <span className="text-fg flex min-w-0 flex-wrap items-center gap-x-2.5 gap-y-1 text-sm font-medium">
          {tr('title')}
          <KvmChannelBadge />
        </span>
        {/* A narrow window has a button of its own under the panel. */}
        <Link to="/screen" className="hidden md:block" onClick={openConsole}>
          <Button type="primary" size="small" icon={<MonitorIcon size={14} />}>
            {tr('open')}
          </Button>
        </Link>
      </div>
      <Link
        to="/screen"
        onClick={openConsole}
        aria-label={tr('open')}
        className="group relative flex aspect-video items-center justify-center overflow-hidden rounded-md bg-black no-underline"
        style={channel && kvm ? { boxShadow: `0 0 0 2px ${colorOf(kvm, channel)}` } : undefined}
      >
        {picture ? (
          <img
            ref={image}
            src={picture}
            alt={tr('title')}
            className="h-full w-full object-contain transition-opacity group-hover:opacity-80"
          />
        ) : (
          <span role="status" className="px-4 text-center text-sm text-white/70">
            {state}
          </span>
        )}
      </Link>
      {kvm?.enabled && kvm.manual && (
        <span role="status" className="text-warning flex items-start gap-1.5 text-xs">
          <TriangleAlertIcon size={14} className="mt-px shrink-0" aria-hidden="true" />
          {manualChangeText(t, kvm)}
        </span>
      )}
      {picture && stale && (
        <span role="status" className="text-fg-muted text-xs">
          {tr('stale')}
        </span>
      )}
    </Panel>
  );
};

// A narrow window's way to the remote console. With the capture off it is
// no longer the main thing on the page and says why; it still leads there,
// since the console says so too and someone who may not switch the capture
// on still gets to it.
export const ScreenButton = () => {
  const { t } = useTranslation();
  const off = useAtomValue(captureOffAtom);
  return (
    <Link to="/screen" className="w-full no-underline">
      <Button
        type={off ? 'default' : 'primary'}
        size="large"
        block
        icon={<MonitorIcon size={18} />}
      >
        {t('overview.screen.openScreen')}
      </Button>
      {off && <div className="text-fg-muted mt-1 text-center text-xs">{t('capture.off')}</div>}
    </Link>
  );
};
