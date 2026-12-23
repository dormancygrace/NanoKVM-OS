import type { TFunction } from 'i18next';

import type { SerialPort } from '@/api/hid-backend.ts';

// The two UARTs of the NanoKVM's header: what the pages offer for a function on a serial port.
export const uartPorts = ['/dev/ttyS1', '/dev/ttyS2'];

// A port as a person knows it: the two of the header by the names printed beside its pins and used in the
// documentation, anything else by its device.
export const portLabel = (device: string) => {
  const index = uartPorts.indexOf(device);
  return index < 0 ? device : `UART${index + 1}`;
};

// The owners the server names (system/serial_ports.hpp), by the key of their translated name.
const ownerKeys: Record<string, string> = {
  'CH9329 HID backend': 'ch9329',
  'XH-HK4401 switch': 'kvmSwitch',
  'the UPS driver (NUT)': 'ups',
  'the serial terminal': 'terminal',
  'IPMI Serial over LAN': 'sol'
};

export const hidBackendOwner = 'CH9329 HID backend';
export const kvmSwitchOwner = 'XH-HK4401 switch';
// The web terminal and Serial over LAN share a port: neither is in the way of the other.
export const consoleOwners = ['the serial terminal', 'IPMI Serial over LAN'];
// The NanoKVM's end of the USB serial port that the computer sees.
export const usbSerialPort = '/dev/ttyGS0';

// Who has the port, for a person: a function of this device by its name in the interface, anything else as the
// server names it.
export function portOwnerName(t: TFunction, port: SerialPort) {
  if (port.owner) {
    const key = ownerKeys[port.owner];
    return key ? t(`settings.serialPorts.owners.${key}`) : port.owner;
  }
  return port.external ? t('settings.serialPorts.owners.other') : '';
}

// The function that holds the port for as long as it is configured (not a terminal that happens to be open):
// such a port cannot be used by anything else until that function is turned off.
export const reservedPort = (ports: SerialPort[], device: string) =>
  ports.find((port) => port.device === device && port.owner !== '' && port.hold === 'service');

// The ports to choose from for one function: free ones and the one this function already has; a port in use
// by another function stays in the list, marked, but cannot be picked. extra: devices offered after the UARTs.
export function portOptions(
  ports: SerialPort[],
  current: string,
  ownOwners: string[],
  extra: string[] = []
) {
  const known = new Map(ports.map((port) => [port.device, port]));
  const devices = [...uartPorts, ...extra];
  // a port that is configured and not one of the two (an adapter, an older setting) stays choosable as it is
  if (current && !devices.includes(current)) devices.unshift(current);
  return devices.map((device) => {
    const port = known.get(device) ?? {
      device,
      present: false,
      owner: '',
      hold: '',
      external: ''
    };
    const busy = Boolean(port.owner) && !ownOwners.includes(port.owner);
    return { value: device, port, busy };
  });
}

// What the server says stands in the way of a change, for a person: the refusals a person meets are said in
// their language, anything else as the server says it.
export function serverMessage(t: TFunction, text: string) {
  const taken = /^(\S+) is (?:reserved|in use) by (.+)$/.exec(text);
  if (taken) {
    const port = { device: taken[1], present: true, owner: taken[2], hold: '', external: '' };
    return t('settings.serialPorts.conflict', {
      device: portLabel(taken[1]),
      owner: portOwnerName(t, port)
    });
  }
  if (text.includes('could not be released')) return t('settings.hidBackend.releaseFailed');
  return text;
}
