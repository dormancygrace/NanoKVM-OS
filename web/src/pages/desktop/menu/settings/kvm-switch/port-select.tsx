import { Select } from 'antd';

import type { SerialPort } from '@/api/hid-backend.ts';
import { portLabel, portOptions } from '@/lib/serial-ports.ts';
import { PortOptionLabel } from '@/components/serial-port-option.tsx';

// The serial port of one function: the two UARTs, the one another function has greyed and marked with its
// owner.
export const PortSelect = ({
  id,
  ports,
  value,
  owner,
  disabled,
  onChange
}: {
  id: string;
  ports: SerialPort[];
  value: string;
  // the owner name of the function that is choosing: its own port is not busy for it
  owner: string;
  disabled?: boolean;
  onChange: (device: string) => void;
}) => (
  <Select
    id={id}
    className="w-64"
    value={value}
    disabled={disabled}
    onChange={onChange}
    optionLabelProp="title"
    options={portOptions(ports, value, [owner]).map((option) => ({
      value: option.value,
      title: portLabel(option.value),
      disabled: option.busy,
      label: <PortOptionLabel port={option.port} busy={option.busy} />
    }))}
  />
);
