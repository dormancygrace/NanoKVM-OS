import { ReactElement, useEffect } from 'react';
import { useAtom } from 'jotai';
import { PercentIcon, ScalingIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import * as storage from '@/lib/localstorage.ts';
import { videoScaleAtom } from '@/jotai/screen.ts';
import { MenuSubmenu } from '@/components/menu-item.tsx';
import { MenuOption, MenuRow } from '@/components/ui/menu.tsx';

const ScaleList = [
  { label: '200', value: 2 },
  { label: '150', value: 1.5 },
  { label: '100', value: 1 },
  { label: '75', value: 0.75 },
  { label: '50', value: 0.5 }
];

export const Scale = (): ReactElement => {
  const { t } = useTranslation();

  const [videoScale, setVideoScale] = useAtom(videoScaleAtom);

  useEffect(() => {
    const scale = storage.getVideoScale();
    if (scale) {
      setVideoScale(scale);
    }
  }, [setVideoScale]);

  async function update(scale: number): Promise<void> {
    setVideoScale(scale);
    storage.setVideoScale(scale);
  }

  const content = (
    <>
      {ScaleList.map((scale) => (
        <MenuOption
          key={scale.value}
          checked={scale.value === videoScale}
          onClick={() => update(scale.value)}
        >
          <span className="flex items-center space-x-0.5">
            <span>{scale.label}</span>
            <PercentIcon size={12} />
          </span>
        </MenuOption>
      ))}
    </>
  );

  return (
    <MenuSubmenu
      title={t('screen.scale')}
      content={content}
      popoverProps={{ placement: 'rightTop', arrow: false, align: { offset: [13, 0] } }}
    >
      {/* The current value, as in the video rows above. */}
      <MenuRow icon={<ScalingIcon size={16} />} detail={`${Math.round(videoScale * 100)}%`}>
        {t('screen.scale')}
      </MenuRow>
    </MenuSubmenu>
  );
};
