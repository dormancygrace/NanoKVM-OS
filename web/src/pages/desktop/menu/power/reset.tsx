import { Popconfirm } from 'antd';
import { useAtomValue } from 'jotai';
import { RotateCcwIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { setGpio } from '@/api/vm.ts';
import { showRequestError } from '@/lib/show-request-error.ts';
import { themeAtom } from '@/jotai/settings.ts';
import { MenuRow } from '@/components/ui/menu.tsx';

import { reportGpioResult } from './report';

type ResetProps = {
  isLoading: boolean;
  setIsLoading: (loading: boolean) => void;
};

export const Reset = ({ isLoading, setIsLoading }: ResetProps) => {
  const { t } = useTranslation();
  const dark = useAtomValue(themeAtom) === 'dark';

  function reset() {
    if (isLoading) return;
    setIsLoading(true);

    setGpio('reset', 800)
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
        title={t('power.resetConfirm')}
        okText={t('power.okBtn')}
        cancelText={t('power.cancelBtn')}
        onConfirm={reset}
        color={dark ? '#404040' : undefined}
      >
        <MenuRow icon={<RotateCcwIcon size={16} />}>{t('power.reset')}</MenuRow>
      </Popconfirm>
    </>
  );
};
