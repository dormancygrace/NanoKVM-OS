export const usbDevices = [
  'keyboard',
  'relative',
  'absolute',
  'network',
  'disk',
  'serial',
  'audio',
  'printer',
  'webcam',
  'agent'
] as const;
export type UsbDevice = (typeof usbDevices)[number];
export type UsbComposition = Record<UsbDevice, boolean> & {
  mode: 'normal' | 'hid-only';
  identity?: UsbIdentity;
  storageIdentity?: StorageIdentity;
  // the writable FAT32 user disk, a third LUN of the virtual storage
  userDisk?: boolean;
};
export type EndpointCost = { in: number; out: number };
// What the connected computer sees in the device descriptor. An empty or
// missing serial number is the chip UID.
export type UsbIdentity = {
  vendorId: string;
  productId: string;
  manufacturer: string;
  product: string;
  serialNumber?: string;
};
// What the port is: a gadget (a device for the computer, with the
// composition), a host for devices attached to the NanoKVM, or off.
export type UsbRole = 'gadget' | 'host' | 'off';
// What the port supplies to a device attached to it: nothing (PCIe), the
// board's 5 V rail (Cube), or the port is itself the power input (Lite).
export type UsbPortPower = 'none' | 'board' | 'shared' | 'pro';
// The mode the settings show. "Disabled" is the off role, and also a gadget
// without any function.
export type UsbModeChoice = 'gadget' | 'host' | 'disabled';
export function modeOf(role: UsbRole, hasFunction: boolean): UsbModeChoice {
  if (role === 'host') return 'host';
  if (role === 'off' || !hasFunction) return 'disabled';
  return 'gadget';
}
export type UsbStatus = UsbComposition & {
  hid: boolean;
  // absent from servers without the host role: a gadget
  role?: UsbRole;
  // what the port supplies to a device attached in the host role
  portPower?: UsbPortPower;
  // image drives the computer sees; absent from servers with a fixed four
  imageDrives?: number;
  revision?: string;
  budget: {
    inUsed: number;
    outUsed: number;
    inLimit: number;
    outLimit: number;
    totalLimit?: number;
  };
  costs: Record<UsbDevice, EndpointCost>;
  identity?: UsbIdentity & { chipSerialNumber?: string; default?: boolean };
};

export const defaultUsbIdentity: UsbIdentity = {
  vendorId: '0x3346',
  productId: '0x1009',
  manufacturer: 'sipeed',
  product: 'NanoKVM'
};

// Identity presets: the factory one, and a neutral name for hosts whose
// endpoint security flags "NanoKVM". No preset carries another vendor's ID;
// a custom VID/PID is typed by hand.
export const usbIdentityPresets: { id: string; identity: UsbIdentity }[] = [
  { id: 'nanokvm', identity: defaultUsbIdentity },
  {
    id: 'generic',
    identity: { ...defaultUsbIdentity, manufacturer: 'Generic', product: 'USB Composite Device' }
  }
];

export function normalizeUsbId(value: string) {
  const match = /^\s*0[xX]([0-9a-fA-F]{1,4})\s*$/.exec(value);
  return match ? `0x${match[1].toLowerCase().padStart(4, '0')}` : value.trim();
}

export function sameIdentity(a?: UsbIdentity, b?: UsbIdentity) {
  const x = { ...defaultUsbIdentity, ...a };
  const y = { ...defaultUsbIdentity, ...b };
  return (
    normalizeUsbId(x.vendorId) === normalizeUsbId(y.vendorId) &&
    normalizeUsbId(x.productId) === normalizeUsbId(y.productId) &&
    x.manufacturer === y.manufacturer &&
    x.product === y.product &&
    (x.serialNumber ?? '') === (y.serialNumber ?? '')
  );
}

// Presets leave the serial number alone, so it does not decide the match.
export function matchingIdentityPreset(identity?: UsbIdentity) {
  return (
    usbIdentityPresets.find((preset) =>
      sameIdentity(preset.identity, { ...defaultUsbIdentity, ...identity, serialNumber: '' })
    )?.id ?? 'custom'
  );
}

// Mirrors the server: 0x0001–0xffff, printable ASCII strings of 1–126
// characters, a serial number of letters, digits, dots, dashes, underscores.
export function identityProblem(identity: UsbIdentity): 'id' | 'string' | 'serial' | undefined {
  for (const id of [identity.vendorId, identity.productId]) {
    const normalized = normalizeUsbId(id);
    if (!/^0x[0-9a-f]{4}$/.test(normalized) || normalized === '0x0000') return 'id';
  }
  for (const s of [identity.manufacturer, identity.product]) {
    if (
      s.length < 1 ||
      s.length > 126 ||
      !/^[\x21-\x7e][\x20-\x7e]*[\x21-\x7e]$|^[\x21-\x7e]$/.test(s)
    )
      return 'string';
  }
  if (identity.serialNumber && !/^[0-9A-Za-z._-]{1,126}$/.test(identity.serialNumber)) {
    return 'serial';
  }
  return undefined;
}

const hid = { keyboard: true, relative: true, absolute: true };
const none = {
  network: false,
  disk: false,
  serial: false,
  audio: false,
  printer: false,
  webcam: false,
  agent: false
};
/*
 * Starting points, in the order shown. The first one is what a fresh install
 * runs (three HID functions and the virtual disk without media), so a new
 * device starts on a preset. The UDC reports the budget: everything at once
 * (HID + network + disk + serial = 8 IN) does not fit, so each preset gives
 * something up, and its description says what.
 */
export const usbPresets: { id: string; composition: UsbComposition }[] = [
  // the fresh-install composition; no network adapter appears on the computer
  { id: 'kvm', composition: { ...hid, ...none, disk: true, mode: 'normal' } },
  { id: 'standard', composition: { ...hid, ...none, network: true, disk: true, mode: 'normal' } },
  { id: 'console', composition: { ...hid, ...none, serial: true, disk: true, mode: 'normal' } },
  // a server managed over its serial login: the serial console and the
  // virtual disk, which carries the helper disk with the script that sets the
  // login up, so the server needs no network; no keyboard or mouse
  {
    id: 'headless',
    composition: {
      keyboard: false,
      relative: false,
      absolute: false,
      ...none,
      serial: true,
      disk: true,
      mode: 'normal'
    }
  },
  // what RustDesk needs: input and the speaker, so it matches a preset
  { id: 'remote', composition: { ...hid, ...none, disk: true, audio: true, mode: 'normal' } },
  { id: 'control', composition: { ...hid, ...none, mode: 'normal' } },
  {
    id: 'disabled',
    composition: {
      keyboard: false,
      relative: false,
      absolute: false,
      ...none,
      userDisk: false,
      mode: 'normal'
    }
  }
];

// The HID-only compatibility profile (USB 1.1 descriptors) has no network,
// disk, audio, printer, webcam or computer agent; it is a property of a composition, not a
// preset.
export function setCompatibilityProfile(
  composition: UsbComposition,
  enabled: boolean
): UsbComposition {
  if (!enabled) return { ...composition, mode: 'normal' };
  return {
    ...composition,
    mode: 'hid-only',
    network: false,
    disk: false,
    audio: false,
    printer: false,
    webcam: false,
    agent: false
  };
}

export function sameComposition(a: UsbComposition, b: UsbComposition) {
  return (
    a.mode === b.mode &&
    sameIdentity(a.identity, b.identity) &&
    sameStorageIdentity(a.storageIdentity, b.storageIdentity) &&
    Boolean(a.userDisk) === Boolean(b.userDisk) &&
    usbDevices.every((name) => a[name] === b[name])
  );
}

export function matchingPreset(composition: UsbComposition) {
  if (!usbDevices.some((name) => composition[name])) return 'disabled';
  return (
    usbPresets.find((preset) =>
      sameComposition(
        {
          ...preset.composition,
          identity: composition.identity,
          storageIdentity: composition.storageIdentity,
          userDisk: composition.userDisk
        },
        composition
      )
    )?.id ?? 'custom'
  );
}

export function endpointUsage(
  composition: UsbComposition,
  costs: UsbStatus['costs']
): EndpointCost {
  return usbDevices.reduce(
    (used, name) =>
      composition[name] ? { in: used.in + costs[name].in, out: used.out + costs[name].out } : used,
    { in: 0, out: 0 }
  );
}

export function fitsBudget(composition: UsbComposition, status: UsbStatus) {
  const used = endpointUsage(composition, status.costs);
  const { inLimit, outLimit, totalLimit } = status.budget;
  return (
    used.in <= inLimit &&
    used.out <= outLimit &&
    used.in + used.out <= (totalLimit ?? inLimit + outLimit)
  );
}

export function toggleDevice(composition: UsbComposition, name: UsbDevice): UsbComposition {
  const enabled = !composition[name];
  // Network/storage additions select the normal profile without a separate mode switch.
  const mode =
    enabled &&
    (name === 'network' ||
      name === 'disk' ||
      name === 'audio' ||
      name === 'printer' ||
      name === 'webcam' ||
      name === 'agent')
      ? 'normal'
      : composition.mode;
  return { ...composition, mode, [name]: enabled };
}

// Whether a composition connects anything: an empty one turns USB off.
export function hasUsbDevice(composition: UsbComposition) {
  return usbDevices.some((name) => composition[name]);
}

export function canToggleDevice(composition: UsbComposition, name: UsbDevice, status: UsbStatus) {
  return composition[name] || fitsBudget(toggleDevice(composition, name), status);
}

export function normalizeUsbStatus(status: UsbStatus): UsbStatus {
  // Display older servers, but require a revision before applying a whole composition.
  return {
    ...status,
    printer: status.printer ?? false,
    webcam: status.webcam ?? false,
    agent: status.agent ?? false,
    audio: status.audio ?? false,
    keyboard: status.keyboard ?? status.hid,
    relative: status.relative ?? status.hid,
    absolute: status.absolute ?? status.hid,
    costs: {
      ...status.costs,
      audio: status.costs.audio ?? { in: 0, out: 1 },
      keyboard: status.costs.keyboard ?? { in: 1, out: 1 },
      relative: status.costs.relative ?? { in: 1, out: 1 },
      absolute: status.costs.absolute ?? { in: 1, out: 1 }
    }
  };
}

// SCSI INQUIRY fields; an empty image name follows the mounted media type.
export type StorageIdentity = { vendor: string; image: string; setup: string; user: string };
export const defaultStorageIdentity: StorageIdentity = {
  vendor: 'NanoKVM',
  image: '',
  setup: 'Setup Disk',
  user: 'User Disk'
};
export function storageIdentityProblem(identity: StorageIdentity) {
  return Object.entries(identity).some(
    ([key, value]) =>
      value.length > (key === 'vendor' ? 8 : 16) ||
      value !== value.trim() ||
      /[^\x20-\x7e]/.test(value)
  );
}
export function sameStorageIdentity(a?: StorageIdentity, b?: StorageIdentity) {
  return (Object.keys(defaultStorageIdentity) as (keyof StorageIdentity)[]).every(
    (key) => (a?.[key] || defaultStorageIdentity[key]) === (b?.[key] || defaultStorageIdentity[key])
  );
}
