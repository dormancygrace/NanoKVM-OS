// The settings navigation as data, the way OpenWrt's LuCI menu.d and
// Cockpit manifests work: every entry names its place, and the list is
// sorted by it. Whether an entry shows (admin, hardware)
// is decided where the pages are rendered, not here.

import { settingsParentOf } from './tabs.ts';

export type SettingsMenuEntry = {
  // The page's address. Where it is shown (its group, the row it is a tab
  // of) is said in tabs.ts.
  id: string;
  // Position among its siblings. Built-ins use steps of 10 so that other
  // entries can go between them.
  order: number;
  // A name from the fixed icon set of the navigation.
  icon?: string;
  // Opened from another page (a collection's list, the sidebar), not shown
  // in the menu. A tab of a row is not shown either, without saying so here.
  hidden?: boolean;
  // A translation key, or a fixed text such as a product name.
  title: { key: string } | { text: string };
};

export const builtinMenu = [
  { id: 'dashboard', order: 10, icon: 'dashboard', title: { key: 'dashboard.title' } },

  // The computer the device is connected to: what it shows, what it is
  // given as keyboard, mouse and USB, its power and what stands between.
  { id: 'host', order: 20, icon: 'monitor', title: { key: 'settings.groups.host' } },
  { id: 'video', order: 10, icon: 'video', title: { key: 'videoSettings.title' } },
  { id: 'video-general', order: 10, title: { key: 'settings.network.general' } },
  { id: 'video-watermark', order: 20, title: { key: 'videoSettings.watermark.title' } },
  { id: 'video-recorder', order: 30, title: { key: 'videoSettings.recorder.title' } },
  { id: 'host-sound', order: 15, icon: 'volume', title: { key: 'settings.sound.title' } },
  { id: 'host-input', order: 20, icon: 'keyboard', title: { key: 'settings.input.title' } },
  { id: 'usb', order: 30, icon: 'usb', title: { key: 'settings.usb.menu' } },
  { id: 'usb-composition', order: 10, title: { key: 'settings.usb.modeMenu' } },
  { id: 'usb-identity', order: 20, title: { key: 'settings.usb.identityMenu' } },
  { id: 'host-power', order: 40, icon: 'power', title: { key: 'settings.hostPower.title' } },
  // A KVM switch in front of the device.
  { id: 'kvmswitch', order: 50, icon: 'kvm-switch', title: { key: 'settings.kvmSwitch.menu' } },
  { id: 'kvmswitch-connection', order: 10, title: { key: 'settings.kvmSwitch.connectionMenu' } },
  { id: 'kvmswitch-channels', order: 20, title: { key: 'settings.kvmSwitch.channelsMenu' } },
  {
    id: 'computer-agent',
    order: 55,
    icon: 'computer-agent',
    title: { key: 'settings.computerAgent.title' }
  },
  { id: 'computer-log', order: 60, icon: 'logs', title: { key: 'computerLog.title' } },

  { id: 'network', order: 30, icon: 'network', title: { key: 'settings.network.title' } },
  {
    id: 'network-general',
    order: 10,
    icon: 'settings',
    title: { key: 'settings.network.general' }
  },
  { id: 'network-wifi', order: 20, icon: 'wifi', title: { key: 'settings.network.wifi.title' } },
  {
    id: 'network-ethernet',
    order: 30,
    icon: 'ethernet',
    title: { key: 'settings.network.ethernet.name' }
  },
  { id: 'network-bluetooth', order: 40, icon: 'bluetooth', title: { text: 'Bluetooth' } },
  { id: 'network-firewall', order: 50, icon: 'shield', title: { key: 'firewall.title' } },
  // Every provider with its state, the installed ones first. A provider's
  // page opens from that list.
  { id: 'vpn', order: 60, icon: 'vpn', title: { key: 'settings.vpn.title' } },
  { id: 'vpn-wireguard', order: 10, hidden: true, title: { text: 'WireGuard' } },
  { id: 'vpn-openvpn', order: 20, hidden: true, title: { text: 'OpenVPN' } },
  { id: 'vpn-tailscale', order: 30, hidden: true, title: { text: 'Tailscale' } },
  { id: 'vpn-netbird', order: 40, hidden: true, title: { text: 'NetBird' } },
  { id: 'vpn-zerotier', order: 50, hidden: true, title: { text: 'ZeroTier' } },

  // Other ways to the computer than this page.
  { id: 'access', order: 40, icon: 'cast', title: { key: 'settings.groups.access' } },
  { id: 'services-bmc', order: 10, icon: 'server', title: { key: 'settings.bmc.title' } },
  { id: 'services-rustdesk', order: 20, icon: 'rustdesk', title: { text: 'RustDesk' } },
  { id: 'services-rtsp', order: 30, icon: 'cast', title: { text: 'RTSP' } },
  { id: 'services-vnc', order: 35, icon: 'cast', title: { text: 'VNC' } },
  { id: 'network-webrtc', order: 40, icon: 'radio-tower', title: { text: 'WebRTC' } },

  // What watches the device and its surroundings, and what acts by itself.
  {
    id: 'monitoring',
    order: 50,
    icon: 'server-cog',
    title: { key: 'settings.groups.monitoring' }
  },
  {
    id: 'services-ups',
    order: 10,
    icon: 'battery',
    title: { key: 'settings.netServices.ups.title' }
  },
  { id: 'services-snmp', order: 20, icon: 'radio-tower', title: { text: 'SNMP' } },
  { id: 'services-lldp', order: 30, icon: 'network', title: { text: 'LLDP' } },
  {
    id: 'services-notifications',
    order: 40,
    icon: 'bell',
    title: { key: 'settings.notifications.title' }
  },
  {
    id: 'services-schedule',
    order: 50,
    icon: 'clock',
    title: { key: 'settings.schedule.title' }
  },

  { id: 'system', order: 60, icon: 'shield', title: { key: 'settings.system.title' } },
  { id: 'system-general', order: 10, icon: 'settings', title: { key: 'settings.system.device' } },
  // Only a device with an LCD has it.
  {
    id: 'system-screensaver',
    order: 15,
    icon: 'screensaver',
    title: { key: 'settings.device.saver.title' }
  },
  { id: 'system-access', order: 20, icon: 'user', title: { key: 'settings.system.access' } },
  { id: 'system-users', order: 10, title: { key: 'settings.account.title' } },
  { id: 'system-sign-in', order: 15, title: { text: 'LDAP, OpenID Connect' } },
  { id: 'system-security', order: 20, title: { key: 'settings.security.title' } },
  { id: 'system-date-time', order: 30, icon: 'clock', title: { key: 'dateTime.title' } },
  { id: 'system-upkeep', order: 40, icon: 'package', title: { key: 'settings.system.upkeep' } },
  { id: 'system-updates', order: 10, title: { key: 'settings.updates.title' } },
  { id: 'software-packages', order: 20, title: { key: 'settings.software.packages' } },
  { id: 'system-recovery', order: 50, icon: 'download', title: { key: 'settings.recovery.title' } },
  {
    id: 'system-health',
    order: 60,
    icon: 'stethoscope',
    title: { key: 'settings.system.diagnostics.title' }
  },
  { id: 'system-diagnostics', order: 10, title: { key: 'settings.system.diagnostics.title' } },
  { id: 'system-events', order: 20, title: { key: 'settings.events.title' } },
  // Opened from the sidebar, which shows it only when /data exists.
  { id: 'files', order: 75, icon: 'folder', hidden: true, title: { key: 'settings.files.menu' } },
  // Opened from the sidebar, which shows it only while a USB camera is attached.
  { id: 'camera', order: 76, icon: 'camera', hidden: true, title: { key: 'camera.title' } },

  { id: 'ai', order: 80, icon: 'sparkles', title: { key: 'settings.ai.title' } },
  {
    id: 'ai-screen-text',
    order: 10,
    icon: 'scan-text',
    title: { key: 'settings.ai.screenText.title' }
  },
  { id: 'ai-agent', order: 20, icon: 'message', title: { text: 'ZeroClaw' } },
  { id: 'ai-mcp', order: 30, icon: 'bot', title: { key: 'settings.mcp.title' } },
  { id: 'ai-tools', order: 40, icon: 'wrench', title: { key: 'settings.ai.tools.title' } },

  { id: 'interface', order: 100, icon: 'palette', title: { key: 'settings.appearance.interface' } },
  {
    id: 'interface-appearance',
    order: 10,
    icon: 'palette',
    title: { key: 'settings.appearance.title' }
  },
  {
    id: 'interface-toolbar',
    order: 20,
    icon: 'layers',
    title: { key: 'settings.appearance.toolbar' }
  },
  {
    id: 'interface-graphics',
    order: 30,
    icon: 'video',
    title: { key: 'settings.appearance.graphics' }
  },
  // after the groups and the account: the last entry of the navigation
  { id: 'about', order: 120, icon: 'info', title: { key: 'settings.about.title' } },
  {
    id: 'about-licenses',
    order: 10,
    hidden: true,
    title: { key: 'settings.about.licenses.title' }
  },
  { id: 'account', order: 110, icon: 'user', title: { key: 'settings.account.title' } }
] as const satisfies readonly SettingsMenuEntry[];

// The ids of the built-in pages: the page table in index.tsx is keyed by
// them, so a misspelt id fails type checking instead of hiding a page.
export type BuiltinMenuId = (typeof builtinMenu)[number]['id'];

// The navigation order: top-level entries by their order, and right after
// each entry what it owns by theirs: a group's rows, a row's tabs, a
// collection's items. An entry whose owner is not in the list is left out.
export function orderMenu(entries: readonly SettingsMenuEntry[]): SettingsMenuEntry[] {
  const byOrder = (a: SettingsMenuEntry, b: SettingsMenuEntry) =>
    a.order - b.order || a.id.localeCompare(b.id);
  const under = (parent: string | undefined): SettingsMenuEntry[] =>
    entries
      .filter((entry) => settingsParentOf(entry.id) === parent)
      .sort(byOrder)
      .flatMap((entry) => [entry, ...under(entry.id)]);
  return under(undefined);
}
