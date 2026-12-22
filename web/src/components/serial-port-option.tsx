import { LockIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import type { SerialPort } from '@/api/hid-backend.ts';
import { portLabel, portOwnerName } from '@/lib/serial-ports.ts';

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

// A port by its name, with its device beside it for the two that have a name of their own.
export const PortName = ({ device }: { device: string }) => {
  const label = portLabel(device);
  return label === device ? (
    <code>{device}</code>
  ) : (
    <span title={device}>
      {label} <code className="text-fg-muted text-xs">{device}</code>
    </span>
  );
};

// One port in a list of ports: its name, and who has it when it cannot be picked.
export const PortOptionLabel = ({ port, busy }: { port: SerialPort; busy: boolean }) => {
  const { t } = useTranslation();
  return (
    <span className="flex items-center justify-between gap-3">
      <span>
        {port.present || busy ? (
          <PortName device={port.device} />
        ) : (
          t('settings.serialPorts.absent', { device: portLabel(port.device) })
        )}
      </span>
      {busy && <PortBusyTag port={port} />}
    </span>
  );
};
