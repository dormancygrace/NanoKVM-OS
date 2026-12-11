import { useContext } from 'react';
import { useSetAtom } from 'jotai';
import { KeyboardIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { isKeyboardOpenAtom } from '@/jotai/keyboard.ts';
import { MobileMenuItemContext } from '@/components/mobile-menu-context';
import { MenuRow } from '@/components/ui/menu.tsx';

export const VirtualKeyboard = () => {
  const { t } = useTranslation();
  const { onRequestMobileMenuDismiss } = useContext(MobileMenuItemContext);
  const setIsKeyboardOpen = useSetAtom(isKeyboardOpenAtom);

  return (
    <MenuRow
      icon={<KeyboardIcon size={18} />}
      onClick={() => {
        setIsKeyboardOpen((o) => !o);
        onRequestMobileMenuDismiss?.();
      }}
    >
      {t('keyboard.virtual')}
    </MenuRow>
  );
};
