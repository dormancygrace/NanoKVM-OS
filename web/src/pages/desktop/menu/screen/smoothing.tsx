import { ReactElement } from 'react';
import { useAtom, useAtomValue } from 'jotai';
import { BlendIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import * as storage from '@/lib/localstorage.ts';
import type { VideoSmoothing } from '@/lib/video-smoothing.ts';
import { smoothingSupportAtom, videoSmoothingAtom } from '@/jotai/screen.ts';
import { MenuSubmenu } from '@/components/menu-item.tsx';
import { MenuOption, MenuRow } from '@/components/ui/menu.tsx';

const LABEL_KEYS: Record<VideoSmoothing, string> = {
  webgl: 'videoSettings.smoothingWebgl',
  canvas: 'videoSettings.smoothingCanvas',
  off: 'videoSettings.smoothingOff'
};

export const Smoothing = (): ReactElement => {
  const { t } = useTranslation();
  const [smoothing, setSmoothing] = useAtom(videoSmoothingAtom);
  const support = useAtomValue(smoothingSupportAtom);

  const items: { value: VideoSmoothing; available: boolean }[] = [
    { value: 'webgl', available: support.webgl },
    { value: 'canvas', available: support.canvas },
    { value: 'off', available: true }
  ];

  function update(next: VideoSmoothing) {
    if (next === smoothing) return;
    storage.setVideoSmoothing(next);
    setSmoothing(next);
  }

  const content = (
    <>
      {items.map((item) => {
        const label = t(LABEL_KEYS[item.value]);
        return (
          <MenuOption
            key={item.value}
            checked={item.value === smoothing}
            disabled={!item.available}
            onClick={() => item.available && update(item.value)}
          >
            <span
              className="whitespace-nowrap"
              title={!item.available ? t('videoSettings.smoothingUnsupported') : undefined}
            >
              {label}
            </span>
          </MenuOption>
        );
      })}
    </>
  );

  return (
    <MenuSubmenu
      title={t('videoSettings.smoothing')}
      content={content}
      popoverProps={{ placement: 'rightTop', arrow: false, align: { offset: [13, 0] } }}
    >
      <MenuRow icon={<BlendIcon size={16} />} detail={t(LABEL_KEYS[smoothing])}>
        {t('videoSettings.smoothing')}
      </MenuRow>
    </MenuSubmenu>
  );
};
