// The device's time zones as the Date & time page lists them: each with its
// UTC offset now, ordered by that offset, found by name or by offset.

export type ZoneOption = {
  value: string;
  label: string;
  // Minutes east of UTC at the moment the list was built.
  offset: number | null;
  disabled: boolean;
  // Lower-case text a typed name is looked up in.
  search: string;
  // A fixed offset without daylight saving time (Etc/GMT-6).
  fixed: boolean;
};

// Etc/GMT-6 is UTC+06:00: the POSIX sign is the reverse of the usual one.
const fixedZone = /^Etc\/GMT([+-])(\d{1,2})$/;

// Minutes east of UTC of the zone at the given moment, from the zone's local
// wall time (works where the longOffset time-zone name does not).
export function zoneOffset(zone: string, at: Date): number | null {
  try {
    const parts = new Intl.DateTimeFormat('en-US', {
      timeZone: zone,
      hourCycle: 'h23',
      year: 'numeric',
      month: 'numeric',
      day: 'numeric',
      hour: 'numeric',
      minute: 'numeric',
      second: 'numeric'
    }).formatToParts(at);
    const part = (type: Intl.DateTimeFormatPartTypes) =>
      Number(parts.find((p) => p.type === type)?.value);
    const wall = Date.UTC(
      part('year'),
      part('month') - 1,
      part('day'),
      part('hour'),
      part('minute'),
      part('second')
    );
    const offset = Math.round((wall - Math.floor(at.getTime() / 1000) * 1000) / 60000);
    return Number.isFinite(offset) ? offset : null;
  } catch {
    // A zone this browser does not know.
    return null;
  }
}

export function formatOffset(minutes: number): string {
  const sign = minutes < 0 ? '-' : '+';
  const abs = Math.abs(minutes);
  const hh = String(Math.floor(abs / 60)).padStart(2, '0');
  const mm = String(abs % 60).padStart(2, '0');
  return `UTC${sign}${hh}:${mm}`;
}

// The browser's zone in the device's list. Browsers may report an older
// name of a zone (Asia/Calcutta); the list has the current one.
const renamed: Record<string, string> = {
  'Africa/Asmera': 'Africa/Asmara',
  'America/Buenos_Aires': 'America/Argentina/Buenos_Aires',
  'America/Catamarca': 'America/Argentina/Catamarca',
  'America/Coral_Harbour': 'America/Atikokan',
  'America/Cordoba': 'America/Argentina/Cordoba',
  'America/Godthab': 'America/Nuuk',
  'America/Indianapolis': 'America/Indiana/Indianapolis',
  'America/Jujuy': 'America/Argentina/Jujuy',
  'America/Louisville': 'America/Kentucky/Louisville',
  'America/Mendoza': 'America/Argentina/Mendoza',
  'Asia/Calcutta': 'Asia/Kolkata',
  'Asia/Katmandu': 'Asia/Kathmandu',
  'Asia/Rangoon': 'Asia/Yangon',
  'Asia/Saigon': 'Asia/Ho_Chi_Minh',
  'Atlantic/Faeroe': 'Atlantic/Faroe',
  'Europe/Kiev': 'Europe/Kyiv',
  'Pacific/Enderbury': 'Pacific/Kanton',
  'Pacific/Ponape': 'Pacific/Pohnpei',
  'Pacific/Truk': 'Pacific/Chuuk',
  'Etc/UTC': 'UTC',
  'Etc/GMT': 'UTC'
};

export function browserZone(zones: readonly string[]): string | undefined {
  let zone: string | undefined;
  try {
    zone = Intl.DateTimeFormat().resolvedOptions().timeZone;
  } catch {
    return undefined;
  }
  if (!zone) return undefined;
  if (zones.includes(zone)) return zone;
  const name = renamed[zone];
  return zones.includes(name) ? name : undefined;
}

export function zoneOptions(
  zones: readonly string[],
  fixedLabel: string,
  at = new Date()
): ZoneOption[] {
  const options = zones.map((zone): ZoneOption => {
    const fixed = fixedZone.exec(zone);
    const offset = fixed
      ? (fixed[1] === '-' ? 1 : -1) * Number(fixed[2]) * 60
      : zoneOffset(zone, at);
    const name = fixed ? fixedLabel : zone.replace(/_/g, ' ');
    return {
      value: zone,
      // Newer device tzdata can contain zones this browser cannot display.
      label: offset === null ? name : `(${formatOffset(offset)}) ${name}`,
      disabled: offset === null,
      offset,
      search: `${name} ${zone}`.toLowerCase(),
      fixed: !!fixed
    };
  });
  // Fixed offsets lead each group. Keep unsupported names at the end.
  options.sort(
    (a, b) =>
      (a.offset ?? Infinity) - (b.offset ?? Infinity) ||
      Number(b.fixed) - Number(a.fixed) ||
      a.search.localeCompare(b.search)
  );
  return options;
}

// "+6", "+06", "UTC+6", "gmt-3:30", "+0530": every zone at that offset.
// Anything else is looked up in the names.
const offsetQuery = /^(?:utc|gmt)?\s*([+\-−])\s*(\d{1,2})(?::?(\d{2}))?$/;

export function matchesZone(query: string, option: ZoneOption): boolean {
  const q = query.trim().toLowerCase();
  if (!q) return true;
  const m = offsetQuery.exec(q);
  if (m) {
    const mm = Number(m[3] ?? 0);
    if (mm >= 60) return false;
    const minutes = (m[1] === '+' ? 1 : -1) * (Number(m[2]) * 60 + mm);
    return option.offset === minutes;
  }
  return option.search.includes(q) || option.label.toLowerCase().includes(q);
}
