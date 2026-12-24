import { atom, getDefaultStore } from 'jotai';

import type { KvmSwitchStatus } from '@/api/kvm-switch.ts';
import { sensorKey, type HostSensor, type HostSensorsStatus } from '@/lib/host-sensors.ts';

export const computers = [
  { host: 'atlas', os: 'Debian GNU/Linux', cpu: 'AMD Ryzen 7 7700', ram: 32, hue: 182 },
  { host: 'orion', os: 'Fedora Linux', cpu: 'AMD Ryzen 9 7900', ram: 64, hue: 255 },
  { host: 'nova', os: 'Ubuntu Server', cpu: 'Intel Core i5-12500', ram: 16, hue: 22 },
  { host: 'cedar', os: 'Alpine Linux', cpu: 'Intel N100', ram: 8, hue: 134 }
];

export const pinsAtom = atom([0, 1, 2, 3, 4, 5]);
export const store = getDefaultStore();
export const channelAtom = atom(1);
export const computerAtom = atom((get) => computers[get(channelAtom) - 1]);

export function switchStatus() {
  const channel = store.get(channelAtom);
  const status: KvmSwitchStatus = {
    enabled: true,
    kind: 'xh-hk4401',
    address: '',
    addressPort: 5000,
    keys: computers.map(() => ''),
    keyHoldMs: 20,
    keyPauseMs: 40,
    buttonNext: true,
    buttonOutput: 'power',
    buttonOutputs: computers.map(() => ''),
    buttonPressMs: 200,
    buttonPauseMs: 300,
    trusted: false,
    blind: false,
    device: 'demo',
    variant: 1,
    baud: 9600,
    confirmTimeoutMs: 1000,
    settleMinMs: 100,
    settleTimeoutMs: 2000,
    names: computers.map((c) => c.host),
    channelEnabled: computers.map(() => true),
    colors: [],
    manual: null,
    channels: computers.length,
    link: 'online',
    lastError: '',
    channel,
    confirmed: true,
    requested: 0,
    switching: '',
    warning: '',
    confirms: true,
    videoSignal: true
  };
  return status;
}

export function sensors() {
  const { host, os, cpu, ram } = store.get(computerAtom);
  const pins = store.get(pinsAtom);
  const sensors: HostSensor[] = [
    { hw: cpu, type: 'cpu', name: 'CPU package', kind: 'temperature', value: 36 + ram / 4 },
    { hw: cpu, type: 'cpu', name: 'CPU load', kind: 'load', value: ram * 0.8 },
    { hw: 'Board', type: 'motherboard', name: 'System fan', kind: 'fan', value: 740 + ram * 10 },
    { hw: 'NVMe', type: 'storage', name: 'SSD', kind: 'temperature', value: 30 + ram / 8 },
    { hw: cpu, type: 'cpu', name: 'Power', kind: 'power', value: 12 + ram / 2 },
    { hw: 'DDR', type: 'memory', name: 'Memory load', kind: 'load', value: 15 + ram / 3 },
    { hw: cpu, type: 'cpu', name: 'Core clock', kind: 'clock', value: 2700 + ram * 12 },
    { hw: 'Board', type: 'motherboard', name: 'Vcore', kind: 'voltage', value: 1.15 }
  ];
  const state: HostSensorsStatus = {
    mode: 'network',
    status: {
      report: {
        host,
        os,
        agent: '1.1.0',
        interval: 5,
        system: { cpu, arch: 'x86_64', memory: ram * 2 ** 30, uptime: 86400 * 3 + 3420 },
        sensors
      },
      transport: 'network',
      age: 1000,
      stale: false
    },
    view: { overrides: {}, pinned: pins.map((index) => sensorKey(sensors[index])) }
  };
  return state;
}
