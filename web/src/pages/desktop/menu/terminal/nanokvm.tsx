import { SquareTerminalIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { MenuRow } from '@/components/ui/menu.tsx';
import { terminalAddress } from '@/pages/terminal/launch.ts';

export const Nanokvm = () => {
  const { t } = useTranslation();

  function openTerminal() {
    window.open(terminalAddress, '_blank');
  }

  return (
    <MenuRow icon={<SquareTerminalIcon size={16} />} onClick={openTerminal}>
      {t('terminal.nanokvm')}
    </MenuRow>
  );
};
