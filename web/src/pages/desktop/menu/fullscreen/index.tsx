import { MaximizeIcon, MinimizeIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { MenuTooltip } from '@/components/menu-tooltip.tsx';
import { MenuIconButton } from '@/components/ui/menu.tsx';

import { toggleFullscreen, useFullscreen } from './state.ts';

export const Fullscreen = () => {
  const { t } = useTranslation();
  const isFullscreen = useFullscreen();

  return (
    <MenuTooltip title={t('fullscreen.toggle')}>
      <MenuIconButton
        label={t('fullscreen.toggle')}
        className="max-sm:hidden"
        onClick={toggleFullscreen}
      >
        {isFullscreen ? <MinimizeIcon size={18} /> : <MaximizeIcon size={18} />}
      </MenuIconButton>
    </MenuTooltip>
  );
};
