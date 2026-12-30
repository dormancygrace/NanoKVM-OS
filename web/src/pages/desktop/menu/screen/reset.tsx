import { useState } from 'react';
import clsx from 'clsx';
import { RefreshCwIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import * as api from '@/api/vm.ts';
import { MenuRow } from '@/components/ui/menu.tsx';

export const Reset = () => {
  const { t } = useTranslation();

  const [isResetting, setIsResetting] = useState(false);

  function reset() {
    if (isResetting) return;
    setIsResetting(true);

    api.resetHdmi().finally(() => {
      setTimeout(() => {
        setIsResetting(false);
      }, 1000);
    });
  }

  return (
    <MenuRow
      icon={
        <RefreshCwIcon className={clsx({ 'text-accent animate-spin': isResetting })} size={18} />
      }
      onClick={reset}
    >
      {t('screen.resetHdmi')}
    </MenuRow>
  );
};
