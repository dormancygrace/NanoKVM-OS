import { LockIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import type { SerialPort } from '@/api/hid-backend.ts';
import { portOwnerName } from '@/lib/serial-ports.ts';

// The mark of a port that another function has: who has it.
export const PortBusyTag = ({ port }: { port: SerialPort }) => {
  const { t } = useTranslation();
  return (
    <span className="text-fg-muted inline-flex items-center gap-1 text-xs whitespace-nowrap">
      <LockIcon size={12} aria-hidden="true" />
      {t('settings.serialPorts.busy', { owner: portOwnerName(t, port) })}
    </span>
  );
};

// One port in a list of ports: its device, and who has it when it cannot be picked.
export const PortOptionLabel = ({ port, busy }: { port: SerialPort; busy: boolean }) => {
  const { t } = useTranslation();
  return (
    <span className="flex items-center justify-between gap-3">
      <span>
        {port.present || busy
          ? port.device
          : t('settings.serialPorts.absent', { device: port.device })}
      </span>
      {busy && <PortBusyTag port={port} />}
    </span>
  );
};
