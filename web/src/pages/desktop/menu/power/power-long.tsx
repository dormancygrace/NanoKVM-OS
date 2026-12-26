import { useState } from 'react';
import { Popconfirm, Slider } from 'antd';
import { useAtomValue } from 'jotai';
import { CirclePowerIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import * as api from '@/api/vm.ts';
import { showRequestError } from '@/lib/show-request-error.ts';
import { themeAtom } from '@/jotai/settings.ts';
import { MenuRow } from '@/components/ui/menu.tsx';

import { reportGpioResult } from './report';

const DEFAULT_POWER_LONG_DURATION_SECONDS = 5;

type PowerLongProps = {
  isLoading: boolean;
  setIsLoading: (loading: boolean) => void;
};

export const PowerLong = ({ isLoading, setIsLoading }: PowerLongProps) => {
  const { t } = useTranslation();
  const dark = useAtomValue(themeAtom) === 'dark';

  const [duration, setDuration] = useState(DEFAULT_POWER_LONG_DURATION_SECONDS);

  function power() {
    if (isLoading) return;
    setIsLoading(true);

    api
      .setGpio('power', duration * 1000)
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
        <MenuRow icon={<CirclePowerIcon size={16} />}>
          {t('power.powerLong')} <span className="text-fg-muted text-xs">{`${duration}s`}</span>
        </MenuRow>
      </Popconfirm>

      <div className="px-3">
        <Slider
          defaultValue={DEFAULT_POWER_LONG_DURATION_SECONDS}
          min={1}
          max={30}
          tooltip={{ placement: 'bottom' }}
          onChange={setDuration}
        />
      </div>
    </>
  );
};
