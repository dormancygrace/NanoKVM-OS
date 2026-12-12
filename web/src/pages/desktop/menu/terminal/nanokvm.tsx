import { SquareTerminalIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { MenuRow } from '@/components/ui/menu.tsx';
import { openShellTerminal } from '@/pages/terminal/launch.ts';

export const Nanokvm = () => {
  const { t } = useTranslation();

  // A new shell: the new tab starts with a copy of this tab's session
  // storage, and with it the serial port or the shell this tab's own
  // terminal was attached to. The launch clears them.
  function openTerminal() {
    openShellTerminal('');
  }

  return (
    <MenuRow icon={<SquareTerminalIcon size={16} />} onClick={openTerminal}>
      {t('terminal.nanokvm')}
    </MenuRow>
  );
};
