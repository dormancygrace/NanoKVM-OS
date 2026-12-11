import { useAtom } from 'jotai';
import { ArrowDownUpIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import * as storage from '@/lib/localstorage.ts';
import { scrollDirectionAtom } from '@/jotai/mouse.ts';
import { MenuSubmenu } from '@/components/menu-item.tsx';
import { MenuOption, MenuRow } from '@/components/ui/menu.tsx';

export const Direction = () => {
  const { t } = useTranslation();

  const [scrollDirection, setScrollDirection] = useAtom(scrollDirectionAtom);

  const directions = [
    { name: t('mouse.scrollUp'), value: -1 },
    { name: t('mouse.scrollDown'), value: 1 }
  ];

  function update(direction: number): void {
    const value = Number(direction);

    setScrollDirection(value);
    storage.setMouseScrollDirection(value);
  }

  const content = (
    <>
      {directions.map((direction) => (
        <MenuOption
          key={direction.value}
          checked={direction.value === scrollDirection}
          onClick={() => update(direction.value)}
        >
          {direction.name}
        </MenuOption>
      ))}
    </>
  );

  return (
    <MenuSubmenu
      title={t('mouse.direction')}
      content={content}
      popoverProps={{ placement: 'rightTop', arrow: false, align: { offset: [14, 0] } }}
    >
      <MenuRow icon={<ArrowDownUpIcon size={18} />}>{t('mouse.direction')}</MenuRow>
    </MenuSubmenu>
  );
};
