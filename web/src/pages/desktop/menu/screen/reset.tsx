import { useState } from 'react';
import { message } from 'antd';
import clsx from 'clsx';
import { RefreshCwIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import * as api from '@/api/vm.ts';
import { MenuRow } from '@/components/ui/menu.tsx';

export const Reset = () => {
  const { t } = useTranslation();

  const [isResetting, setIsResetting] = useState(false);

  async function reset() {
    if (isResetting) return;
    setIsResetting(true);

    try {
      const { code, msg } = await api.resetHdmi();
      if (code !== 0) message.error(msg || t('error.title'));
    } catch {
      message.error(t('error.title'));
    } finally {
      setTimeout(() => {
        setIsResetting(false);
      }, 1000);
    }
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
