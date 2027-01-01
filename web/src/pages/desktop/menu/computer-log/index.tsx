import { useEffect, useState } from 'react';
import { LogsIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { getComputerLogSettings } from '@/api/computer-log.ts';
import { MenuTooltip } from '@/components/menu-tooltip.tsx';
import { MenuIconButton } from '@/components/ui/menu.tsx';

// The computer's log in a tab of its own, beside the remote screen. On the bar
// while the log is on.
export const ComputerLog = () => {
  const { t } = useTranslation();
  const [on, setOn] = useState(false);

  useEffect(() => {
    let active = true;
    getComputerLogSettings()
      .then((rsp) => {
        if (active && rsp.code === 0) setOn(rsp.data.mode !== 'off');
      })
      .catch(() => {});
    return () => {
      active = false;
    };
  }, []);

  if (!on) return null;
  return (
    <MenuTooltip title={t('computerLog.title')}>
      <MenuIconButton
        label={t('computerLog.title')}
        onClick={() => window.open('/#/computer-log?popout=1', '_blank', 'noopener')}
      >
        <LogsIcon size={18} />
      </MenuIconButton>
    </MenuTooltip>
  );
};
