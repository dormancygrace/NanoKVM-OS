import { useAtom } from 'jotai';
import { EyeOffIcon, HandIcon, MousePointerIcon, PlusIcon, TextCursorIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import * as ls from '@/lib/localstorage.ts';
import { mouseStyleAtom } from '@/jotai/mouse.ts';
import { MenuSubmenu } from '@/components/menu-item.tsx';
import { MenuOption, MenuRow } from '@/components/ui/menu.tsx';

export const Cursor = () => {
  const { t } = useTranslation();

  const [mouseStyle, setMouseStyle] = useAtom(mouseStyleAtom);

  const mouseStyles = [
    { name: t('mouse.default'), icon: <MousePointerIcon size={14} />, value: 'cursor-default' },
    { name: t('mouse.grab'), icon: <HandIcon size={14} />, value: 'cursor-grab' },
    { name: t('mouse.cell'), icon: <PlusIcon size={14} />, value: 'cursor-cell' },
    { name: t('mouse.text'), icon: <TextCursorIcon size={14} />, value: 'cursor-text' },
    { name: t('mouse.hide'), icon: <EyeOffIcon size={14} />, value: 'cursor-none' }
  ];

  function updateMouseStyle(style: string) {
    setMouseStyle(style);
    ls.setMouseStyle(style);
  }

  const content = (
    <>
      {mouseStyles.map((style) => (
        <MenuOption
          key={style.value}
          checked={style.value === mouseStyle}
          icon={style.icon}
          onClick={() => updateMouseStyle(style.value)}
        >
          {style.name}
        </MenuOption>
      ))}
    </>
  );

  return (
    <MenuSubmenu
      title={t('mouse.cursor')}
      content={content}
      popoverProps={{ placement: 'rightTop', arrow: false, align: { offset: [14, 0] } }}
    >
      <MenuRow icon={<MousePointerIcon size={18} />}>{t('mouse.cursor')}</MenuRow>
    </MenuSubmenu>
  );
};
