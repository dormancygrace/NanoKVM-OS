import { useAtomValue, useSetAtom } from 'jotai';
import { SquareDashedMousePointerIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import * as ls from '@/lib/localstorage.ts';
import { client } from '@/lib/websocket.ts';
import { effectiveMouseModeAtom, mouseModeAtom } from '@/jotai/mouse.ts';
import { MenuSubmenu } from '@/components/menu-item.tsx';
import { MenuOption, MenuRow } from '@/components/ui/menu.tsx';

export const MouseMode = () => {
  const { t } = useTranslation();

  const mouseMode = useAtomValue(effectiveMouseModeAtom);
  const setMouseMode = useSetAtom(mouseModeAtom);

  const mouseModes = [
    { name: t('mouse.absolute'), value: 'absolute' },
    { name: t('mouse.relative'), value: 'relative' }
  ];

  function updateMouseMode(mode: string) {
    setMouseMode(mode);
    ls.setMouseMode(mode);

    if (mode === 'relative') {
      client.close();
      setTimeout(() => {
        client.connect();
      }, 500);
    }
  }

  const content = (
    <>
      {mouseModes.map((mode) => (
        <MenuOption
          key={mode.value}
          checked={mode.value === mouseMode}
          onClick={() => updateMouseMode(mode.value)}
        >
          {mode.name}
        </MenuOption>
      ))}
    </>
  );

  return (
    <MenuSubmenu
      title={t('mouse.mode')}
      content={content}
      popoverProps={{ placement: 'rightTop', arrow: false, align: { offset: [14, 0] } }}
    >
      <MenuRow icon={<SquareDashedMousePointerIcon size={18} />}>{t('mouse.mode')}</MenuRow>
    </MenuSubmenu>
  );
};
