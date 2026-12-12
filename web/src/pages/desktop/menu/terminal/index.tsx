import { Divider, type PopoverProps } from 'antd';
import { SquareTerminalIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { MenuItem } from '@/components/menu-item.tsx';
import { MenuRow, MenuTitle } from '@/components/ui/menu.tsx';
import { openSerialTerminal } from '@/pages/terminal/launch.ts';

import { Nanokvm } from './nanokvm';
import { SerialPort } from './serial-port';
import { Sessions } from './sessions';
import { useTerminals } from './state.ts';

// label, className, placement: the button outside a toolbar (see MenuItem).
export const Terminal = ({
  label = false,
  className,
  placement
}: {
  label?: boolean;
  className?: string;
  placement?: PopoverProps['placement'];
} = {}) => {
  const { t } = useTranslation();
  const { serialEnabled, sessions, maxSessions, refresh } = useTerminals();

  const content = (
    <div className="min-w-[200px]">
      <MenuTitle>{t('terminal.title')}</MenuTitle>

      <Divider style={{ margin: '10px 0 15px 0' }} />

      <Nanokvm />
      {serialEnabled && (
        <MenuRow
          icon={<SquareTerminalIcon size={16} />}
          onClick={() =>
            openSerialTerminal(new URLSearchParams({ port: '/dev/ttyGS0' }).toString())
          }
        >
          {t('terminal.usbSerial')}
        </MenuRow>
      )}
      <SerialPort />
      <Sessions sessions={sessions} max={maxSessions} onChange={() => void refresh()} />
    </div>
  );

  return (
    <MenuItem
      title={t('terminal.title')}
      icon={<SquareTerminalIcon size={18} />}
      content={content}
      fresh
      label={label}
      className={className}
      placement={placement}
      onOpenChange={(open) => {
        if (open) void refresh();
      }}
    />
  );
};
