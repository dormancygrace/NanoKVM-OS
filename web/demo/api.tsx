import { renderToStaticMarkup } from 'react-dom/server';

import { noComputerAgent } from '@/lib/computer-agent.ts';
import { sensorKey } from '@/lib/host-sensors';
import {
  defaultUsbIdentity,
  endpointUsage,
  usbPresets,
  type UsbStatus
} from '@/lib/usb-composition';
import type { VideoCapabilities } from '@/lib/video-model';

import { channelAtom, computers, pinsAtom, sensors, store, switchStatus } from './device';
import { Display } from './display';
import { setting } from './fixtures';

const MiB = 1024 ** 2;
const memory = {
  zram: {
    available: true,
    enabled: false,
    sizeMiB: 64,
    usedBytes: 0,
    priority: 100,
    algorithm: 'lz4'
  },
  sd: { available: true, enabled: false, sizeMiB: 256, usedBytes: 0, priority: 10 },
  totalBytes: 242 * MiB,
  availableBytes: 154 * MiB,
  usedBytes: 88 * MiB,
  cachedBytes: 12 * MiB,
  videoBytes: 0,
  videoMemory: { shared: true, sizeMiB: 144 },
  swapTotalBytes: 0,
  swapUsedBytes: 0
};
const system = {
  hostname: 'nanokvm-demo',
  kernel: 'Linux',
  architecture: 'riscv64',
  cores: 1,
  uptime: 193200,
  cpu: null,
  cpuUsage: 12,
  load: ['0.12', '0.08', '0.06'],
  temperature: 47,
  cpuFrequency: 1000,
  storage: [
    {
      path: '/data',
      total: 30000 * MiB,
      free: 23000 * MiB,
      used: 7000 * MiB,
      available: true,
      readOnly: false
    }
  ],
  interfaces: [
    {
      kind: 'ethernet',
      name: 'eth0',
      mac: '02:00:00:00:00:01',
      mtu: 1500,
      enabled: true,
      up: true,
      connected: true,
      wireless: false,
      addresses: ['192.0.2.10/24'],
      received: 28 * MiB,
      sent: 157 * MiB
    }
  ]
};
const usb: UsbStatus = {
  ...usbPresets[0].composition,
  role: 'gadget',
  identity: defaultUsbIdentity,
  hid: true,
  revision: '1',
  budget: { inLimit: 6, outLimit: 7, inUsed: 0, outUsed: 0 },
  costs: {
    keyboard: { in: 1, out: 1 },
    absolute: { in: 1, out: 1 },
    relative: { in: 1, out: 1 },
    network: { in: 2, out: 1 },
    serial: { in: 2, out: 1 },
    disk: { in: 1, out: 1 },
    audio: { in: 0, out: 1 },
    printer: { in: 1, out: 1 },
    webcam: { in: 2, out: 0 },
    agent: { in: 1, out: 1 }
  }
};
const video = {
  inputWidth: 1920,
  inputHeight: 1080,
  width: 1920,
  height: 1080,
  outputWidth: 1920,
  outputHeight: 1080,
  videoOutputWidth: 1920,
  videoOutputHeight: 1080,
  mjpegOutputWidth: 1920,
  mjpegOutputHeight: 1080,
  fps: 60,
  measuredFps: 60,
  effectiveFps: 60,
  quality: 80,
  bitRate: 8000,
  bitRateAuto: true,
  codec: 'h264',
  transport: 'direct'
};
const hdmi = { enabled: true, signal: true, viewerCount: 1, idleTimeout: 0, output: true };
const files = ['alpine-standard.iso', 'debian-netinst.iso', 'rescue.img'];
let file = '';
let cdrom = 1;
const computerAgent = {
  usb: true,
  fingerprint: '7F3A 91C2 04DE 5B68',
  status: { ...noComputerAgent, connected: true, system: 'windows' },
  approval: false,
  version: '1.3.0',
  ours: true,
  removable: true,
  removal: '',
  settings: { clipboard: true, files: true, terminal: false }
};
const host = {
  mode: 'agent',
  serial: { port: 'ttyGS0', state: 'idle' },
  network: { interface: 'usb0', addresses: [], path: '' },
  agent: { available: false, path: '', size: 0 },
  agentVersion: '1.3.0',
  disk: { attached: false, stale: false, wanted: false },
  watchdog: { action: 'off', minutes: 5, armed: false, last: '' }
};
let overrides = {};
const branding = {
  title: 'NanoKVM OS',
  startPage: 'overview',
  logoRevision: '',
  faviconRevision: '',
  customLogoAvailable: false,
  customFaviconAvailable: false,
  buttonColor: '#45E9A0'
};
const names = computers.map((c) => c.host);
type Body = Record<string, unknown>;
// What a Linux computer sent before its disk failed: level, program, text.
const logLines: [number, string, string][] = [
  [6, 'systemd', 'Started nginx.service - A high performance web server.'],
  [5, 'sudo', 'admin : TTY=pts/0 ; PWD=/home/admin ; USER=root ; COMMAND=/usr/bin/apt upgrade'],
  [4, 'kernel', 'nvme nvme0: I/O 128 QID 3 timeout, aborting'],
  [4, 'smartd', 'Device: /dev/nvme0, Critical Warning (0x04): reliability degraded'],
  [3, 'kernel', 'EXT4-fs error (device nvme0n1p2): ext4_find_entry:1446: inode #131073'],
  [0, 'kernel', 'Kernel panic - not syncing: Attempted to kill init! exitcode=0x00000007']
];
const logStart = Date.now() - 60000;
function computerLog({ after, level = 7, source, text = '', crash }: Body) {
  const entries = logLines.map(([level, source, text], i) => ({
    position: i * 100,
    received: logStart + i * 4200,
    level,
    via: source === 'kernel' ? 'netconsole' : 'agent',
    from: source === 'kernel' ? '192.0.2.20' : '',
    time: source === 'kernel' ? '' : new Date(logStart + i * 4200).toISOString(),
    host: 'server',
    source,
    code: '',
    text,
    cut: false,
    skipped: 0
  }));
  const shown = entries.filter(
    (entry) =>
      entry.level <= Number(level) &&
      (!source || entry.source === source) &&
      entry.text.toLowerCase().includes(String(text).toLowerCase())
  );
  const end = entries.length * 100;
  return {
    log: 'demo',
    begin: 0,
    end,
    more: false,
    entries: after === undefined ? shown : [],
    crashedAt: crash ? parseInt(String(crash)) : 0,
    saved: !!crash
  };
}

function handle(path: string, body: Body) {
  const fixture = setting(path, body);
  if (fixture !== undefined) return fixture;
  switch (path) {
    case '/api/vm/hostname':
      if (typeof body.hostname === 'string') system.hostname = body.hostname;
      return { hostname: system.hostname };
    case '/api/vm/memory/swap':
      if (body.kind === 'zram' || body.kind === 'sd')
        Object.assign(memory[body.kind], {
          enabled: body.enabled,
          sizeMiB: body.sizeMiB,
          usedBytes: 0
        });
      return memory;
    case '/api/vm/memory/status':
      return memory;

    case '/api/auth/account':
      return { username: 'admin', role: 'admin' };
    case '/api/auth/recheck':
      return { fresh: true, totp: false };
    case '/api/auth/idle':
    case '/api/auth/activity':
      return { available: true, limit: 0, left: 0, limits: [0, 300, 900, 3600] };
    case '/api/auth/users':
      return { users: [{ username: 'admin', role: 'admin', totp: false }] };
    case '/api/vm/info':
      return {
        model: 'NanoKVM PCIe · Demo',
        application: '5.4.0',
        ips: [{ type: 'eth0', addr: '192.0.2.10' }],
        mdns: 'nanokvm-demo.local',
        deviceKey: 'demo'
      };
    case '/api/stream/state':
      return { active: true, selected: true, codec: 'h264' };
    case '/api/vm/hardware':
      return { version: 'PCIE', atx: false, atxLeds: true };
    case '/api/vm/reboot':
      window.location.replace('./');
      return {};

    case '/api/extensions/ups/status':
    case '/api/extensions/lldp/status':
    case '/api/extensions/snmp/status':
      return { installed: false, enabled: false, running: false };
    case '/api/extensions/openvpn/status':
    case '/api/extensions/wireguard/status':
      return { available: false, profiles: [] };
    case '/api/extensions/tailscale/status':
    case '/api/extensions/netbird/status':
    case '/api/extensions/zerotier/status':
      return { state: 'notInstall', ip: '', name: '' };
    case '/api/extensions/tailscale/certificate':
      return { state: 'notInstall', domain: '', stored: false, running: false };
    case '/api/computer-log':
      return computerLog(body);
    case '/api/vm/journal':
      return { entries: [] };
    case '/api/download/image/enabled':
      return { enabled: true };
    case '/api/branding':
      return branding;
    case '/api/branding/button-color':
      branding.buttonColor = String(body.color || '#45E9A0');
      return branding;
    case '/api/branding/start-page':
      return Object.assign(branding, { startPage: body.page });
    case '/api/vm/usb/printer/jobs':
      return { jobs: [] };
    case '/api/vm/usb/devices':
      return { devices: [], portPower: 'none' };
    case '/api/vm/usb/role':
      return Object.assign(usb, body);
    case '/api/vm/usb-internet':
      return { enabled: false, state: 'off', hostAccess: false };
    case '/api/storage/netboot':
      return {
        enabled: false,
        secureBoot: false,
        ipxe: '',
        netbootxyz: '',
        checkedAt: '',
        menuFetches: 0,
        usbNetwork: usb.network,
        virtualDisk: usb.disk,
        usbInternet: { enabled: false, state: 'off' },
        browserMedia: false
      };
    case '/api/storage/remote':
      return { connected: false };
    case '/api/storage/user-disk':
      return {
        exists: false,
        sizes: [256, 512, 1024],
        enabled: false,
        attached: false,
        file: '',
        label: ''
      };
    case '/api/download/image/status':
      return {
        status: 'idle',
        percentage: '0%',
        file: '',
        totalBytes: 0,
        bytesPerSecond: 0,
        downloadedBytes: 0
      };
    case '/api/vm/video/capabilities':
      return capabilities;
    case '/api/vm/video':
      if (typeof body.monitor === 'number') capabilities.monitor.selected = body.monitor;
      if (body.transport === 'direct' || body.transport === 'webrtc' || body.transport === 'mjpeg')
        capabilities.stream.transport = body.transport;
      Object.assign(video, body);
      return capabilities;
    case '/api/vm/web-title':
      if (typeof body.title === 'string') branding.title = body.title;
      return { title: branding.title };
    case '/api/vm/live-status':
      return {
        hdmi,
        usb,
        atx: false,
        atxLeds: true,
        powerOn: true,
        gpio: { pwr: true, hdd: false },
        audio: { audio: false },
        input: null
      };
    case '/api/vm/dashboard':
      return { system: { ...system, now: Date.now() }, memory, application: '5.4.0' };
    case '/api/vm/screen':
      return Object.assign(video, body);
    case '/api/vm/hdmi':
      return hdmi;
    case '/api/vm/hdmi/enable':
    case '/api/vm/hdmi/disable':
      hdmi.enabled = path.endsWith('enable');
      return hdmi;
    case '/api/vm/hdmi/output':
      hdmi.output = body.enabled === true;
      return hdmi;
    case '/api/vm/screen/preview':
      return new Blob([renderToStaticMarkup(<Display />)], { type: 'image/svg+xml' });
    case '/api/kvm-switch':
    case '/api/kvm-switch/settings':
    case '/api/kvm-switch/select': {
      if (typeof body.channel === 'number' && computers[body.channel - 1])
        store.set(channelAtom, body.channel);
      for (const [i] of names.entries()) {
        const value = body[`name${i + 1}`];
        if (typeof value === 'string') names[i] = value;
      }
      return {
        ...switchStatus(),
        names,
        result: { switched: true, confirmed: true, usbReady: true }
      };
    }
    case '/api/vm/computer-agent': {
      for (const name of ['clipboard', 'files', 'terminal'] as const)
        if (typeof body[name] === 'boolean') computerAgent.settings[name] = body[name];
      return computerAgent;
    }
    case '/api/vm/computer-agent/remove':
      return Object.assign(computerAgent, { removal: 'asked' });
    case '/api/vm/host-sensors':
    case '/api/vm/host-sensors/view':
    case '/api/vm/host-sensors/watchdog': {
      const keys = sensors().status.report!.sensors.map(sensorKey);
      if (Array.isArray(body.pinned))
        store.set(
          pinsAtom,
          body.pinned.map((key) => keys.indexOf(key)).filter((i) => i >= 0)
        );
      if (body.overrides) overrides = body.overrides;
      if (typeof body.mode === 'string') host.mode = body.mode;
      if (path.endsWith('/watchdog')) Object.assign(host.watchdog, body);
      const snapshot = sensors();
      return { ...snapshot, ...host, view: { ...snapshot.view, overrides } };
    }
    case '/api/vm/device/virtual': {
      Object.assign(usb, body);
      const used = endpointUsage(usb, usb.costs);
      return { ...usb, budget: { ...usb.budget, inUsed: used.in, outUsed: used.out } };
    }
    case '/api/storage/image':
      return { files };
    case '/api/storage/image/mounted':
      return { file, presented: true };
    case '/api/storage/image/mount':
      file = String(body.file || '');
      cdrom = Number(!!body.cdrom);
      return {};
    case '/api/storage/cdrom':
      return { cdrom };
    case '/api/network/peers':
      return { peers: [] };
  }
}

// The demo has no transport. Unknown operations never fall through to the network.
let signedIn = false;
async function request({ url, data, params }: { url: string; data?: Body; params?: Body }) {
  if (url === '/api/auth/login') {
    signedIn = data?.username === 'admin' && data?.password === 'admin';
    return { code: signedIn ? 0 : -2, data: null };
  }
  if (url === '/api/auth/logout') {
    signedIn = false;
    window.location.replace('./');
    return { code: 0, data: null };
  }
  if (!signedIn && url !== '/api/branding') return { code: -2, data: null };
  const value = handle(
    url.split('?')[0],
    data ?? (url === '/api/computer-log' ? params : undefined) ?? {}
  );

  if (value instanceof Blob) return value;
  return value === undefined
    ? { code: -1, msg: 'Unavailable in the demo' }
    : { code: 0, data: structuredClone(value), msg: '' };
}
export const http = {
  request,
  delete: (url: string) => request({ url }),
  get: (url: string) => request({ url }),
  post: (url: string, data: Body) => request({ url, data })
};

const modes = [720, 1080].map((height) => ({
  height,
  width: (height * 16) / 9,
  available: true,
  rates: [30, 60]
}));
const capabilities: VideoCapabilities = {
  input: { width: 1920, height: 1080, fps: 60, maxFps: 60, receiver: 'LT6911UXC' },
  monitor: {
    programmable: true,
    requiresPowerCycle: false,
    powerCyclePending: false,
    followsStreamRate: false,
    selected: 1080,
    refreshHz: 60,
    modes,
    portrait: { enabled: false, resolution: 0, profiles: [] }
  },
  stream: {
    limits: modes,
    rateTiers: [{ longSide: 1920, shortSide: 1080, fps: 60 }],
    minFps: 5,
    maxFps: 60,
    transport: 'direct'
  },
  transports: { direct: ['h264', 'h265'], webrtc: ['h264', 'h265'], mjpeg: ['mjpeg'] },
  videoMemoryMiB: 144
};
