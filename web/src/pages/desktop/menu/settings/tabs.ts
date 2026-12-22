// Settings navigation: groups, collections and the ids older links and
// requests still use.

// A tab id "<group>-<page>" is shown inside its expandable group.
export const settingsGroups = [
  'video',
  'usb',
  'kvmswitch',
  'network',
  'vpn',
  'services',
  'system',
  'ai',
  'interface'
] as const;
export type SettingsGroup = (typeof settingsGroups)[number];

// The group's own entry, which expands it instead of opening a page.
export const isSettingsGroup = (id: string): id is SettingsGroup =>
  (settingsGroups as readonly string[]).includes(id);

// A group whose own entry also opens a page: the list of what is in it.
// That page has no entry of its own.
const settingsGroupPages: Partial<Record<SettingsGroup, string>> = { vpn: 'vpn-overview' };
export const settingsGroupPage = (group: string): string | undefined =>
  isSettingsGroup(group) ? settingsGroupPages[group] : undefined;

export const settingsGroupOf = (id: string): SettingsGroup | undefined =>
  settingsGroups.find((group) => id.startsWith(`${group}-`));

// A collection is one navigation entry whose page lists its items; an item
// page "<collection>-<item>" opens from that list and is not in the menu.
// (The VPN providers were one; they are the pages of a group now.)
const settingsCollections = ['about'] as const;
type SettingsCollection = (typeof settingsCollections)[number];

export const settingsCollectionOf = (id: string): SettingsCollection | undefined =>
  settingsCollections.find((collection) => id.startsWith(`${collection}-`));

// The navigation entry that owns a page: its group or its collection.
export const settingsParentOf = (id: string) => settingsGroupOf(id) ?? settingsCollectionOf(id);

// Pages that moved: Device is part of System > General, Extensions became
// Software, and VPN providers were briefly inside Network.
const aliases: Record<string, string> = {
  // Video became a group: its general settings and the watermark.
  video: 'video-general',
  appearance: 'interface-appearance',
  interface: 'interface-appearance',
  // USB became a group: its composition and its identity.
  usb: 'usb-composition',
  kvmswitch: 'kvmswitch-connection',
  device: 'system-general',
  'device-general': 'system-general',
  system: 'system-general',
  'system-software': 'software-packages',
  network: 'network-general',
  'date-time': 'system-date-time',
  tailscale: 'vpn-tailscale',
  // VPN became a group: the list of its providers is the group's own page.
  vpn: 'vpn-overview',
  'network-tailscale': 'vpn-tailscale',
  'network-netbird': 'vpn-netbird',
  'network-wireguard': 'vpn-wireguard',
  'network-openvpn': 'vpn-openvpn',
  // HTTPS, its certificate and SSH moved to System > Security.
  security: 'system-security',
  // Software was a group with one page: the packages are an entry of the
  // navigation themselves (the page keeps its id).
  software: 'software-packages',
  extensions: 'software-packages',
  // Links to the Add-ons page: its packages are part of the OS or installed
  // from the pages that use them.
  'software-addons': 'software-packages',
  // MCP moved from System to the AI group.
  'system-mcp': 'ai-mcp',
  ai: 'ai-screen-text',
  // Redfish/IPMI and RustDesk moved to Services.
  'system-bmc': 'services-bmc',
  'software-rustdesk': 'services-rustdesk',
  'extensions-rustdesk': 'services-rustdesk'
};

export const resolveSettingsTab = (id: string) => aliases[id] ?? id;
