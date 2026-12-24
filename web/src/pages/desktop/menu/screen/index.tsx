import { useState } from 'react';
import { Button } from 'antd';
import { useAtomValue, useSetAtom } from 'jotai';
import { ClapperboardIcon, MonitorIcon, SettingsIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { getEncoderCodec } from '@/lib/encoder';
import { videoModeAtom, videoSessionCountAtom } from '@/jotai/screen';
import { menuCloseSignalAtom, settingsRequestAtom } from '@/jotai/settings';
import { useResponsiveDevice } from '@/hooks/useResponsiveDevice';
import { MenuItem } from '@/components/menu-item';
import { useDismissMobileMenu } from '@/components/mobile-menu-context';

import { DelayToggle } from './delay-toggle';
import { QuickVideo } from './quick-video';
import { Scale } from './scale';

export const Screen = () => {
  const { t } = useTranslation();
  const mode = useAtomValue(videoModeAtom);
  const sessions = useAtomValue(videoSessionCountAtom);
  const codec = getEncoderCodec();
  const streamLabel =
    mode === 'mjpeg'
      ? 'MJPEG'
      : `${mode === 'direct' ? 'Direct' : 'WebRTC'} · ${codec === 'h265' ? 'H.265' : 'H.264'}`;
  const openSettings = useSetAtom(settingsRequestAtom);
  const closeMenu = useSetAtom(menuCloseSignalAtom);
  const dismissMobileMenu = useDismissMobileMenu();
  const { isMobilePortrait } = useResponsiveDevice();
  const [open, setOpen] = useState(false);
  const content = (
    <div className="flex! w-80 max-w-full min-w-0 flex-col gap-1">
      <div className="flex flex-wrap items-center justify-between gap-x-4 gap-y-1 px-3 py-2 text-sm">
        <span className="text-fg-muted flex items-center gap-2">
          <ClapperboardIcon size={18} />
          {t(mode === 'mjpeg' ? 'screen.video' : 'screen.codec')}
        </span>
        <span className="text-info font-medium whitespace-nowrap">{streamLabel}</span>
      </div>
      <QuickVideo open={open} />
      <Scale />
      {mode !== 'mjpeg' && <DelayToggle />}
      <div className="border-line my-1 border-t" />
      <Button
        type="text"
        className="text-fg hover:bg-tint/10 rounded-control flex! h-9 items-center gap-2 px-3 text-sm"
        onClick={() => {
          // Collapsing the mobile rail unmounts Settings and discards its open dialog.
          // Close only the popover while the settings request is being handled.
          if (isMobilePortrait) dismissMobileMenu();
          else closeMenu((n) => n + 1);
          openSettings('video');
        }}
      >
        <SettingsIcon size={18} />
        {t('videoSettings.open')}
      </Button>
    </div>
  );
  // Keep hidden content fresh so QuickVideo receives open=false and stops polling.
  return (
    <MenuItem
      title={
        sessions === null
          ? t('screen.title')
          : `${t('screen.title')} · ${t('screen.sessions', { count: sessions })}`
      }
      icon={
        <span className="relative inline-flex" aria-hidden="true">
          <MonitorIcon size={18} />
          {sessions !== null && (
            <span
              aria-hidden="true"
              style={sessions > 0 ? { backgroundColor: '#38bdf8' } : undefined}
              className={`pointer-events-none absolute -top-1 -right-1 flex h-4 w-4 items-center justify-center rounded-full font-mono text-[11px] leading-none font-bold ring-2 ring-neutral-800 ${sessions > 99 ? 'text-[7px]!' : sessions > 9 ? 'text-[9px]!' : ''} ${sessions > 0 ? 'text-[#0a0a0a]' : 'text-fg bg-neutral-600'}`}
            >
              {sessions > 99 ? '99+' : sessions}
            </span>
          )}
        </span>
      }
      content={content}
      fresh
      onOpenChange={setOpen}
    />
  );
};
