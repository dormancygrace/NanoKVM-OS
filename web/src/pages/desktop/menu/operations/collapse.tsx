import { XIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { MenuTooltip } from '@/components/menu-tooltip.tsx';
import { MenuIconButton } from '@/components/ui/menu.tsx';

interface CollapseProps {
  toggleMenu(expanded: boolean): void;
}

export const Collapse = ({ toggleMenu }: CollapseProps) => {
  const { t } = useTranslation();

  return (
    <MenuTooltip title={t('menu.collapse')}>
      <MenuIconButton label={t('menu.collapse')} onClick={() => toggleMenu(false)}>
        <XIcon size={18} />
      </MenuIconButton>
    </MenuTooltip>
  );
};
