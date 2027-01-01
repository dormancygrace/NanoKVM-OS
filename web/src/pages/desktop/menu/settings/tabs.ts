// Settings navigation: groups, rows with tabs, collections and the ids older
// links and requests still use.

// The sections of the settings. Each expands to show its rows.
export const settingsGroups = [
  'host',
  'network',
  'access',
  'monitoring',
  'system',
  'ai',
  'interface'
] as const;
export type SettingsGroup = (typeof settingsGroups)[number];

// The group's own entry, which expands it instead of opening a page.
export const isSettingsGroup = (id: string): id is SettingsGroup =>
  (settingsGroups as readonly string[]).includes(id);

// A set is one navigation row whose pages are tabs above the page: the row
// opens its first page, and each page keeps its own id and address.
const settingsSets: Record<string, readonly string[]> = {
  video: ['video-general', 'video-watermark', 'video-recorder'],
  usb: ['usb-composition', 'usb-identity'],
  kvmswitch: ['kvmswitch-connection', 'kvmswitch-channels'],
  'system-access': ['system-users', 'system-sign-in', 'system-security'],
  'system-upkeep': ['system-updates', 'software-packages'],
  'system-health': ['system-diagnostics', 'system-events']
};
export const isSettingsSet = (id: string) => Object.keys(settingsSets).includes(id);
export const settingsSetPages = (id: string): readonly string[] => settingsSets[id] ?? [];
export const settingsSetOf = (id: string): string | undefined =>
  Object.keys(settingsSets).find((set) => settingsSets[set].includes(id));

// A collection is one navigation entry whose page lists its items; an item
// page "<collection>-<item>" opens from that list and is not in the menu.
const settingsCollections = ['about', 'vpn'] as const;
type SettingsCollection = (typeof settingsCollections)[number];

export const settingsCollectionOf = (id: string): SettingsCollection | undefined =>
  settingsCollections.find((collection) => id.startsWith(`${collection}-`));

// The rows of each group. A page keeps its id (its address) wherever it is
// listed, so the id says where a page came from, not where it is.
const groupRows: Record<SettingsGroup, readonly string[]> = {
  host: [
    'video',
    'host-sound',
    'host-input',
    'usb',
    'host-power',
    'kvmswitch',
    'computer-agent',
    'computer-log'
  ],
  network: [
    'network-general',
    'network-wifi',
    'network-ethernet',
    'network-bluetooth',
    'network-firewall',
    'vpn'
  ],
  access: ['services-bmc', 'services-rustdesk', 'services-rtsp', 'services-vnc', 'network-webrtc'],
  monitoring: [
    'services-ups',
    'services-snmp',
    'services-lldp',
    'services-notifications',
    'services-schedule'
  ],
  system: [
    'system-general',
    'system-screensaver',
    'system-access',
    'system-date-time',
    'system-upkeep',
    'system-recovery',
    'system-health'
  ],
  ai: ['ai-screen-text', 'ai-agent', 'ai-mcp', 'ai-tools'],
  interface: ['interface-appearance', 'interface-toolbar', 'interface-graphics']
};

// About has its own entry below the groups in the settings navigation.

// The navigation row a page is shown under: itself, the set it is a tab of,
// or the collection it is an item of.
const settingsRowOf = (id: string) => settingsSetOf(id) ?? settingsCollectionOf(id) ?? id;

// The group that expands to show a page (or the row it is under).
export const settingsGroupOf = (id: string): SettingsGroup | undefined => {
  const row = settingsRowOf(id);
  return settingsGroups.find((group) => groupRows[group].includes(row));
};

// The navigation entry that owns an entry: the set or the collection of a
// page, the group of a row.
export const settingsParentOf = (id: string) =>
  settingsSetOf(id) ?? settingsCollectionOf(id) ?? settingsGroupOf(id);

// Ids that name another page now: a row or a group named alone, and pages
// that moved or merged.
const aliases: Record<string, string> = {
  // A row with tabs opens on its first one.
  video: 'video-general',
  usb: 'usb-composition',
  kvmswitch: 'kvmswitch-connection',
  'system-access': 'system-users',
  'system-upkeep': 'system-updates',
  'system-health': 'system-diagnostics',
  // A group named alone opens on its first page.
  host: 'video-general',
  network: 'network-general',
  access: 'services-bmc',
  monitoring: 'services-ups',
  system: 'system-general',
  ai: 'ai-screen-text',
  interface: 'interface-appearance',
  appearance: 'interface-appearance',
  device: 'system-general',
  'device-general': 'system-general',
  // Memory and swap are part of System > Device.
  'system-memory': 'system-general',
  'system-software': 'software-packages',
  'date-time': 'system-date-time',
  tailscale: 'vpn-tailscale',
  // The list of the VPN providers is the VPN row's own page.
  'vpn-overview': 'vpn',
  'network-tailscale': 'vpn-tailscale',
  'network-netbird': 'vpn-netbird',
  'network-wireguard': 'vpn-wireguard',
  'network-openvpn': 'vpn-openvpn',
  // HTTPS, its certificate and SSH moved to System > Security.
  security: 'system-security',
  // Software was a group with one page: the packages are a tab beside the
  // updates (the page keeps its id).
  software: 'software-packages',
  extensions: 'software-packages',
  // Links to the Add-ons page: its packages are part of the OS or installed
  // from the pages that use them.
  'software-addons': 'software-packages',
  // MCP moved from System to the AI group.
  'system-mcp': 'ai-mcp',
  // Services was split: what reaches the computer from outside is Remote
  // access, what watches and acts is Monitoring and tasks. The pages keep
  // their ids.
  services: 'services-bmc',
  // The sensors are part of the page of NanoKVM OS Agent.
  'services-host-sensors': 'computer-agent',
  'system-bmc': 'services-bmc',
  'software-rustdesk': 'services-rustdesk',
  'extensions-rustdesk': 'services-rustdesk'
};

export const resolveSettingsTab = (id: string) => aliases[id] ?? id;
