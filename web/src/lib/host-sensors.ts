// The managed computer's sensor readings and its description as the server
// hands them on: the kinds, their units, how the dashboard orders and prints
// them, and which of them the overview shows.

export type HostSensor = { hw: string; type: string; name: string; kind: string; value: number };

// What the computer is, as its agent read it. Every part may be missing: an
// older agent sends none, and a computer does not name all of them. memory
// is bytes, uptime seconds since the system started.
export type HostSystem = {
  vendor?: string;
  model?: string;
  board?: string;
  serial?: string;
  bios?: string;
  cpu?: string;
  arch?: string;
  cores?: number;
  threads?: number;
  memory?: number;
  uptime?: number;
  addresses?: string[];
};

export type HostReport = {
  host: string;
  os: string;
  agent: string;
  interval: number;
  limited?: boolean;
  system?: HostSystem;
  sensors: HostSensor[];
};

// GET /api/vm/host-sensors, as far as the pages that only show it need it.
export type HostSensorsStatus = {
  mode: 'off' | 'agent' | 'serial' | 'network';
  status: { report: HostReport | null; transport: string; age: number; stale: boolean };
  view: { overrides: Record<string, boolean>; pinned?: string[] };
};

// Kind: unit and decimals, in the order the dashboard lists kinds. The same
// kinds as the server's hostsensors package; the agent converts to the unit.
const kinds: Record<string, [unit: string, decimals: number]> = {
  temperature: ['°C', 1],
  fan: ['RPM', 0],
  control: ['%', 0],
  voltage: ['V', 3],
  current: ['A', 2],
  power: ['W', 1],
  load: ['%', 1],
  level: ['%', 1],
  clock: ['MHz', 0],
  frequency: ['Hz', 0],
  data: ['GB', 1],
  smalldata: ['MB', 0],
  throughput: ['B/s', 0],
  energy: ['mWh', 0],
  humidity: ['%', 0],
  flow: ['L/h', 0],
  noise: ['dBA', 0],
  factor: ['', 2]
};
const kindOrder = Object.keys(kinds);

// What the dashboard shows before "all readings" is asked for.
export const mainKinds = new Set(['temperature', 'fan', 'voltage', 'power']);

const typeOrder = [
  'cpu',
  'motherboard',
  'gpu',
  'memory',
  'storage',
  'network',
  'cooler',
  'psu',
  'battery'
];

// A reading as its number and its unit. A rate of bytes is printed in the
// unit that keeps the number short.
export function sensorParts(sensor: HostSensor): { value: string; unit: string } {
  if (sensor.kind === 'throughput') {
    const steps = ['B/s', 'KB/s', 'MB/s', 'GB/s'];
    let value = Math.max(0, sensor.value);
    let step = 0;
    while (value >= 1000 && step < steps.length - 1) {
      value /= 1024;
      step++;
    }
    return { value: value.toFixed(step === 0 || value >= 100 ? 0 : 1), unit: steps[step] };
  }
  const [unit, decimals] = kinds[sensor.kind] ?? ['', 1];
  return { value: sensor.value.toFixed(decimals), unit };
}

export function sensorValue(sensor: HostSensor): string {
  const { value, unit } = sensorParts(sensor);
  return unit ? `${value} ${unit}` : value;
}

// How full a reading is, 0 to 100, for the readings that have a top: a share
// (load, level, fan control, humidity) and a temperature, whose scale ends
// where parts are throttled.
export function sensorFill(sensor: HostSensor): number | undefined {
  if (!['load', 'level', 'control', 'humidity', 'temperature'].includes(sensor.kind))
    return undefined;
  return Math.max(0, Math.min(100, sensor.value));
}

// A reading that asks for attention: a hot part, a full disk or memory.
export function sensorTone(sensor: HostSensor): 'danger' | 'warning' | undefined {
  if (sensor.kind === 'temperature') {
    return sensor.value >= 90 ? 'danger' : sensor.value >= 80 ? 'warning' : undefined;
  }
  if (sensor.kind === 'load' && /space|memory|swap/i.test(sensor.name)) {
    return sensor.value >= 95 ? 'danger' : sensor.value >= 85 ? 'warning' : undefined;
  }
  return undefined;
}

// Agents can use the computer's name as the hardware label for system-wide readings.
export function sensorHardwareLabel(hardware: string, host: string): string {
  return hardware.trim().toLowerCase() === host.trim().toLowerCase() ? '' : hardware;
}

export type HostSensorGroup = { hardware: string; type: string; sensors: HostSensor[] };

// Readings by the part they belong to: processor and board first, each
// part's readings by kind and otherwise in the agent's order.
export function groupSensors(sensors: HostSensor[]): HostSensorGroup[] {
  const groups = new Map<string, HostSensorGroup>();
  for (const sensor of sensors) {
    const key = `${sensor.type}\u0000${sensor.hw}`;
    let group = groups.get(key);
    if (!group) {
      group = { hardware: sensor.hw || sensor.type, type: sensor.type, sensors: [] };
      groups.set(key, group);
    }
    group.sensors.push(sensor);
  }
  const rank = (list: string[], value: string) => {
    const index = list.indexOf(value);
    return index < 0 ? list.length : index;
  };
  const result = [...groups.values()];
  for (const group of result)
    group.sensors = group.sensors
      .map((sensor, index) => ({ sensor, index }))
      .sort(
        (a, b) =>
          rank(kindOrder, a.sensor.kind) - rank(kindOrder, b.sensor.kind) || a.index - b.index
      )
      .map((item) => item.sensor);
  return result
    .map((group, index) => ({ group, index }))
    .sort(
      (a, b) => rank(typeOrder, a.group.type) - rank(typeOrder, b.group.type) || a.index - b.index
    )
    .map((item) => item.group);
}

// The agent as its report names it: "nanokvm-sensors/1.2.3 windows".
export function agentInfo(agent: string): { version: string; system: string } | undefined {
  const match = /^nanokvm-sensors\/(\S+)(?:\s+(.+))?$/.exec(agent);
  return match ? { version: match[1], system: match[2] ?? '' } : undefined;
}

// Whether version a is newer than b (numbers separated by dots).
export function newerVersion(a: string, b: string): boolean {
  const parts = (v: string) => v.split('.').map((n) => Number.parseInt(n, 10) || 0);
  const x = parts(a);
  const y = parts(b);
  for (let i = 0; i < Math.max(x.length, y.length); i++)
    if ((x[i] ?? 0) !== (y[i] ?? 0)) return (x[i] ?? 0) > (y[i] ?? 0);
  return false;
}

// A reading's name across reports: the server's hostsensors.Key.
export const sensorKey = (sensor: HostSensor) =>
  [sensor.type, sensor.hw, sensor.kind, sensor.name].join('\t');

// Shown: the administrator's choice for this reading, or a main kind.
export const isShown = (sensor: HostSensor, overrides: Record<string, boolean>) =>
  overrides[sensorKey(sensor)] ?? mainKinds.has(sensor.kind);

// The exceptions to store after a choice: the readings of this report whose
// choice differs from the default, and the earlier exceptions of readings
// the report does not have now (a drive that is unplugged keeps its choice).
export function viewOverrides(
  sensors: HostSensor[],
  choice: Record<string, boolean>,
  previous: Record<string, boolean>
): Record<string, boolean> {
  const present = new Set(sensors.map(sensorKey));
  const result = Object.fromEntries(Object.entries(previous).filter(([key]) => !present.has(key)));
  for (const sensor of sensors) {
    const key = sensorKey(sensor);
    const shown = choice[key] ?? mainKinds.has(sensor.kind);
    if (shown !== mainKinds.has(sensor.kind)) result[key] = shown;
  }
  return result;
}

// How many readings the overview's card holds (the server's max_pinned).
export const maxPinned = 12;

// The least a tile of the overview is wide, and the space between two.
export const tileWidth = 140;
export const tileGap = 8;

// tileColumns: how many of count tiles stand in a row of this width. As many
// as fit make the fewest rows; of the ways to fill that many rows the evenest
// is taken, so nine tiles with room for four a row stand three by three and
// not four, four and one.
export const tileColumns = (count: number, width: number) => {
  if (count < 1) return 1;
  const fit = Math.max(1, Math.floor((width + tileGap) / (tileWidth + tileGap)));
  const rows = Math.ceil(count / fit);
  return Math.ceil(count / rows);
};

// The readings the overview shows while none are chosen: what says at a
// glance how the computer is, one of each, in this order. The names are the
// agents': LibreHardwareMonitor's on Windows, the kernel's on Linux.
const glance: ((sensor: HostSensor) => number)[] = [
  // the processor's temperature: the whole package before a core
  (s) =>
    s.type === 'cpu' && s.kind === 'temperature'
      ? /package|tctl|tdie|average/i.test(s.name)
        ? 2
        : 1
      : 0,
  // its load: the whole processor
  (s) =>
    s.kind === 'load' && /^(processor load|cpu total)$/i.test(s.name)
      ? 2
      : s.kind === 'load' && s.type === 'cpu' && /total/i.test(s.name)
        ? 1
        : 0,
  // the memory in use, as a share
  (s) =>
    s.kind === 'load' && /^memory( used)?$/i.test(s.name) && !/virtual/i.test(s.hw)
      ? s.type === 'memory' || s.type === 'other'
        ? 2
        : 1
      : 0,
  // a fan that turns
  (s) => (s.kind === 'fan' && s.value > 0 ? (/cpu/i.test(s.name) ? 2 : 1) : 0),
  // the graphics card
  (s) => (s.type === 'gpu' && s.kind === 'temperature' ? (/core/i.test(s.name) ? 2 : 1) : 0),
  // a drive's temperature and how full it is
  (s) =>
    s.type === 'storage' && s.kind === 'temperature'
      ? /composite|^temperature/i.test(s.name)
        ? 2
        : 1
      : 0,
  (s) => (s.type === 'storage' && s.kind === 'load' && /used space/i.test(s.name) ? 1 : 0),
  // what the processor draws
  (s) => (s.type === 'cpu' && s.kind === 'power' ? (/package/i.test(s.name) ? 2 : 1) : 0),
  // what comes in over the network
  (s) => (s.type === 'network' && s.kind === 'throughput' && /download/i.test(s.name) ? 1 : 0)
];

export function defaultPinned(sensors: HostSensor[]): HostSensor[] {
  const result: HostSensor[] = [];
  for (const rank of glance) {
    let best: HostSensor | undefined;
    let score = 0;
    for (const sensor of sensors) {
      const value = rank(sensor);
      if (value > score && !result.includes(sensor)) {
        best = sensor;
        score = value;
      }
    }
    if (best) result.push(best);
  }
  return result;
}

// The readings of the overview's card: the chosen ones the report has, in
// the order they were chosen, or the glance while none are chosen.
export function pinnedSensors(sensors: HostSensor[], pinned: string[] | undefined): HostSensor[] {
  if (!pinned?.length) return defaultPinned(sensors);
  const byKey = new Map(sensors.map((sensor) => [sensorKey(sensor), sensor]));
  return pinned.flatMap((key) => byKey.get(key) ?? []).slice(0, maxPinned);
}

// The computer's model in one line: its maker and its name, the maker not
// repeated when the name starts with it.
export function systemModel(system: HostSystem | undefined): string {
  const vendor = system?.vendor?.trim() ?? '';
  const model = system?.model?.trim() ?? '';
  if (!vendor || model.toLowerCase().startsWith(vendor.toLowerCase())) return model || vendor;
  return model ? `${vendor} ${model}` : vendor;
}

// Bytes of memory as the size printed on the module: 67108864000 is "62.5 GiB".
export function memorySize(bytes: number | undefined): string {
  if (!bytes || bytes <= 0) return '';
  const gib = bytes / 1073741824;
  if (gib >= 1024) return `${(gib / 1024).toFixed(1)} TiB`;
  if (gib >= 1) return `${gib.toFixed(gib >= 100 ? 0 : 1)} GiB`;
  return `${Math.round(bytes / 1048576)} MiB`;
}

// Seconds since the system started, as the dashboard prints a duration.
export function uptimeParts(seconds: number | undefined) {
  if (!seconds || seconds <= 0) return undefined;
  return {
    days: Math.floor(seconds / 86400),
    hours: Math.floor((seconds % 86400) / 3600),
    minutes: Math.floor((seconds % 3600) / 60)
  };
}
