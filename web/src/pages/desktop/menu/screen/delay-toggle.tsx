import { useAtom } from 'jotai';
import { ActivityIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { setVideoDelayShown } from '@/lib/localstorage.ts';
import { videoDelayShownAtom } from '@/jotai/screen.ts';
import { MenuRow } from '@/components/ui/menu.tsx';

// Shows or hides the delay by stages over the picture.
export const DelayToggle = () => {
  const { t } = useTranslation();
  const [shown, setShown] = useAtom(videoDelayShownAtom);
  return (
    <MenuRow
      icon={<ActivityIcon size={16} />}
      detail={t(shown ? 'screen.delay.on' : 'screen.delay.off')}
      aria-pressed={shown}
      onClick={() => {
        setShown(!shown);
        setVideoDelayShown(!shown);
      }}
    >
      {t('screen.delay.title')}
    </MenuRow>
  );
};
