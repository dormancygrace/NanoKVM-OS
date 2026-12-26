import { Popconfirm } from 'antd';
import { useAtomValue } from 'jotai';
import { PowerIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import * as api from '@/api/vm.ts';
import { showRequestError } from '@/lib/show-request-error.ts';
import { themeAtom } from '@/jotai/settings.ts';
import { MenuRow } from '@/components/ui/menu.tsx';

import { reportGpioResult } from './report';

type PowerShortProps = {
  isLoading: boolean;
  setIsLoading: (loading: boolean) => void;
};

export const PowerShort = ({ isLoading, setIsLoading }: PowerShortProps) => {
  const { t } = useTranslation();
  const dark = useAtomValue(themeAtom) === 'dark';

  function power() {
    if (isLoading) return;
    setIsLoading(true);

    api
      .setGpio('power', 800)
      .then((rsp) => reportGpioResult(rsp, t))
      .catch((err) => showRequestError(err))
      .finally(() => {
        setIsLoading(false);
      });
  }

  return (
    <>
      <Popconfirm
        placement="bottomLeft"
        title={t('power.powerConfirm')}
        okText={t('power.okBtn')}
        cancelText={t('power.cancelBtn')}
        onConfirm={power}
        color={dark ? '#404040' : undefined}
      >
        <MenuRow icon={<PowerIcon size={16} />}>{t('power.powerShort')}</MenuRow>
      </Popconfirm>
    </>
  );
};
