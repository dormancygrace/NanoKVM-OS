import { http } from '@/lib/http.ts';

export type DNSMode = 'manual' | 'dhcp';
export type EthernetMode = 'dhcp' | 'static';
// Autonegotiation, or a fixed speed (Mb/s) and duplex.
export type EthernetLinkMode = 'auto' | '100full' | '100half' | '10full' | '10half';

export type EthernetConfig = {
  enabled: boolean;
  adminUp: boolean;
  linkUp: boolean;
  mode: EthernetMode;
  interface: string;
  address: string;
  subnetMask: string;
  gateway: string;
  vlanEnabled: boolean;
  vlanId: number;
  linkMode: EthernetLinkMode;
  // The link as it runs: Mb/s and duplex; 0 and '' without a link.
  linkSpeed: number;
  linkDuplex: '' | 'full' | 'half';
  // IPv4 address (CIDR) now on eth0 or its VLAN; absent without one.
  currentAddress?: string;
};

// wake on lan
export function wol(mac: string, networkInterface: string) {
  const data = {
    mac,
    interface: networkInterface
  };
  return http.post('/api/network/wol', data);
}

export function getWolInterfaces() {
  return http.get<{ interfaces: string[] }>('/api/network/wol/interfaces');
}

// get wake-on-lan macs history
export function getWolMacs() {
  return http.get<{ macs: string[] }>('/api/network/wol/mac');
}

// Adds an address to the list without waking it; a name renames a listed one.
export function addWolMac(mac: string, name: string) {
  return http.post<null>('/api/network/wol/mac', { mac, name });
}

export type LanHost = { mac: string; addresses: string[]; name: string };

// The computers that answer on an interface's network now; takes seconds.
export function scanWol(networkInterface: string) {
  return http.get<{ network: string; hosts: LanHost[] }>('/api/network/wol/scan', {
    interface: networkInterface
  });
}

export function deleteWolMac(mac: string) {
  const data = {
    mac
  };
  return http.delete('/api/network/wol/mac', data);
}

// set Mac name
export function setWolMacName(mac: string, name: string) {
  return http.post('/api/network/wol/mac/name', { mac, name });
}

// get wifi information
export function getWiFi() {
  return http.get<WifiStatus>('/api/network/wifi');
}

// connect wifi without auth (only available in wifi configuration mode)
export function connectWifiNoAuth(ssid: string, password: string, apPassword?: string) {
  const data = {
    ssid,
    password
  };
  return http.post('/api/network/wifi', data, {
    headers: {
      'X-AP-Key': apPassword || ''
    },
    sensitive: true
  });
}

// verify ap login
export function verifyApLogin(apPassword: string) {
  return http.post(
    '/api/network/wifi/verify',
    {},
    {
      headers: {
        'X-AP-Key': apPassword || ''
      },
      sensitive: true
    }
  );
}

export function getDNS() {
  return http.get('/api/network/dns');
}

export function setDNS(mode: DNSMode, servers: string[]) {
  return http.post('/api/network/dns', { mode, servers });
}

export type StunMode = 'default' | 'custom' | 'off';

export type WebRTCServers = {
  stunMode: StunMode;
  stun: string[];
  defaultStun: string[];
  turn: { address: string; username: string; hasCredential: boolean };
  dtlsCipher: DTLSCipher;
};

export type DTLSCipher = 'chacha20' | 'aes-gcm';

// The STUN and TURN servers of WebRTC video, audio and RustDesk.
export function getWebRTCServers() {
  return http.get<WebRTCServers>('/api/network/webrtc');
}

// credential: empty keeps the stored TURN password; an empty address removes TURN.
export function setWebRTCServers(body: {
  stunMode: StunMode;
  stun: string[];
  turn: { address: string; username: string; credential: string };
  dtlsCipher: DTLSCipher;
}) {
  return http.post('/api/network/webrtc', body, { sensitive: true });
}

export function getEthernet() {
  return http.get<EthernetConfig>('/api/network/ethernet');
}

// force: applied without the trial, so nothing is undone if the device is
// lost; the response then carries no trial.
export function setEthernet(
  config: Omit<
    EthernetConfig,
    'interface' | 'adminUp' | 'linkUp' | 'linkSpeed' | 'linkDuplex' | 'currentAddress'
  >,
  force = false
) {
  return http.post<{ trial?: NetworkTrial }>('/api/network/ethernet', { ...config, force });
}

// A network change on trial: the device undoes it unless it is confirmed
// within expiresIn seconds from an address it can be reached at. hosts are
// where to look for it, the most likely first.
export type NetworkTrial = {
  id: string;
  token: string;
  expiresIn: number;
  hosts: string[];
};

export function confirmNetworkTrial(token: string, timeout?: number) {
  return http.post<null>('/api/network/trial/confirm', { token }, { timeout, sensitive: true });
}

export type GatewayPreference = 'auto' | 'ethernet' | 'wifi';
export type GatewayRoute = {
  interface: string;
  gateway: string;
  metric: number;
  // The Ethernet gateway check's last result; absent when it is off.
  reachable?: boolean;
  // Below Wi-Fi until the check passes again.
  demoted: boolean;
};
export type GatewayStatus = {
  preferred: GatewayPreference;
  routes: GatewayRoute[];
};

export function getGatewayPreference() {
  return http.get<GatewayStatus>('/api/network/gateway');
}

export function setGatewayPreference(preferred: GatewayPreference) {
  return http.post<null>('/api/network/gateway', { preferred });
}

export type GatewayCheckMethod = 'arp' | 'icmp';
export type GatewayCheck = {
  enabled: boolean;
  method: GatewayCheckMethod;
  // Optional host behind the gateway, pinged through Ethernet.
  host: string;
};
// The setting and the Ethernet default route's state: gateway is empty
// without one, reachable absent while the check is off or without carrier.
export type GatewayCheckStatus = GatewayCheck & {
  gateway: string;
  carrier: boolean;
  reachable?: boolean;
  demoted: boolean;
  // The device has Wi-Fi to move to; without it only DHCP restarts.
  wifi: boolean;
};

export function getGatewayCheck() {
  return http.get<GatewayCheckStatus>('/api/network/ethernet/gateway-check');
}

export function setGatewayCheck(check: GatewayCheck) {
  return http.post<null>('/api/network/ethernet/gateway-check', check);
}

// Ethernet and Wi-Fi each have an IPv6 setting of their own: automatic
// (SLAAC and DHCPv6) or a static address, as for IPv4.
export type IPv6Mode = 'dhcpv6' | 'static';
export type IPv6Interface = {
  name: 'eth0' | 'wlan0';
  enabled: boolean;
  mode: IPv6Mode | '';
  // The static address with its prefix length, and the optional gateway.
  address: string;
  gateway: string;
  // DHCPv6 mode: one more fixed address with its prefix length, such as a
  // unique local one, beside the automatic ones. Missing on an older server.
  extra?: string;
  active: boolean;
  present: boolean;
};
export type IPv6Status = {
  enabled: boolean;
  active: boolean;
  supported: boolean;
  addresses: {
    interface: string;
    address: string;
    scope: 'global' | 'linkLocal' | 'private';
    mtu: number;
    // Where a global address of Ethernet or Wi-Fi came from.
    // duplicate: another host on the link has the address.
    source?: 'slaac' | 'dhcpv6' | 'static' | 'duplicate';
  }[];
  // Missing on a server from before the per-interface setting.
  interfaces?: IPv6Interface[];
};

export function getIPv6() {
  return http.get<IPv6Status>('/api/network/ipv6');
}

export function setIPv6(
  iface: IPv6Interface['name'],
  setting: {
    enabled: boolean;
    mode?: IPv6Mode;
    address?: string;
    gateway?: string;
    extra?: string;
  }
) {
  return http.post<null>('/api/network/ipv6', { ...setting, interface: iface });
}

export type WifiBand = '2.4' | '5';

// The administrator's access point, instead of joining a network. password
// is write-only: empty keeps the stored one. channel 0: chosen by a scan.
// subnet: three octets of a private /24, empty for the derived one.
export type WifiAP = {
  enabled: boolean;
  ssid: string;
  password?: string;
  band: WifiBand;
  channel: number;
  hidden: boolean;
  subnet: string;
  // Clients reach the internet through the device.
  internet: boolean;
  // DNS servers for its clients with internet (IPv4, up to three); empty:
  // the device's own.
  dns: string[];
};
export type WifiAPStatus = WifiAP & {
  passwordSet: boolean;
  running: boolean;
  address: string;
  stations: WifiAPStation[];
  // The device's DNS servers, which its clients get without a list.
  deviceDns: string[];
  // Per band, the channels the Wi-Fi country allows an access point now;
  // missing while Wi-Fi is off.
  channels?: Partial<Record<WifiBand, number[]>>;
  // The band it runs on (or would start on). A 5 GHz access point runs on
  // 2.4 GHz until a country allows it: bandFallback says why.
  bandInUse?: WifiBand;
  bandFallback?: 'country_unset' | 'country_disallows';
};
// A device on the access point; ip and hostname come with its lease.
export type WifiAPStation = {
  mac: string;
  ip?: string;
  hostname?: string;
  signal?: number;
  // Seconds.
  connected: number;
  // The last transmit rate to it, Mbit/s.
  rate?: number;
};

export function getWifiAP() {
  return http.get<WifiAPStatus>('/api/network/wifi/ap');
}

export function setWifiAP(ap: WifiAP) {
  // No trial when the request did not come over Wi-Fi.
  return http.post<{ trial?: NetworkTrial }>('/api/network/wifi/ap', ap, { sensitive: true });
}

export type WifiStatus = {
  supported: boolean;
  enabled: boolean;
  apMode: boolean;
  // The administrator's access point is up; Wi-Fi joins no network.
  accessPoint: boolean;
  // With accessPoint: the devices on it; ssid is its name.
  apStations?: number;
  connected: boolean;
  ssid: string;
  model: string;
  bands: WifiBand[];
  band: WifiBand | '';
  preferredBand: WifiBand;
  busy: boolean;
  error: string;
  connection?: WifiConnection;
  // The page reaches the device over Wi-Fi.
  thisConnection?: boolean;
};
// The current association; a value the driver does not report is missing.
export type WifiConnection = {
  frequency: number;
  channel?: number;
  width?: string;
  signal?: number;
  linkSpeed?: number;
  generation?: number;
  keyMgmt?: string;
  ip?: string;
};
export type WifiSecurity = 'wpa' | 'wpa-wpa2' | 'wpa2' | 'wpa3' | 'wpa2-wpa3' | 'open';
export type WifiNetwork = {
  bssid: string;
  ssid: string;
  band: WifiBand;
  signal: number;
  security: WifiSecurity | 'unsupported';
};
export type WifiProfile = {
  ssid: string;
  password: string;
  band: WifiBand;
  preferredBand?: WifiBand;
  hidden: boolean;
  security: WifiSecurity;
  // Join again after a reboot or when it comes in range (default: yes).
  autoConnect?: boolean;
};
// A network the device has joined; passwords never leave it.
export type SavedWifiNetwork = {
  ssid: string;
  security: WifiSecurity | 'personal';
  hidden: boolean;
  autoConnect: boolean;
  current: boolean;
};
export function getSavedWifi() {
  return http.get<SavedWifiNetwork[]>('/api/network/wifi/saved');
}
export function connectSavedWifi(ssid: string) {
  return http.post('/api/network/wifi/saved/connect', { ssid });
}
export function forgetSavedWifi(ssid: string) {
  return http.post('/api/network/wifi/saved/forget', { ssid });
}
export function disconnectWifi() {
  return http.post('/api/network/wifi/disconnect');
}

export function setWifiEnabled(enabled: boolean) {
  return http.post('/api/network/wifi/enabled', { enabled });
}
export function setWifiBandPreference(preferredBand: WifiBand) {
  return http.post('/api/network/wifi/band-preference', { preferredBand });
}
// The regulatory country: ISO 3166-1 alpha-2 in capitals, or '00' (world).
// active is the one in force, empty while Wi-Fi is off. supported: the
// countries of the kernel's regulatory database (missing when the device
// cannot read it); no other comes into force.
export type WifiCountry = { country: string; active: string; supported?: string[] };
export function getWifiCountry() {
  return http.get<WifiCountry>('/api/network/wifi/country');
}
export function setWifiCountry(country: string) {
  // A trial when the request came over Wi-Fi and Wi-Fi restarts.
  return http.post<WifiCountry & { trial?: NetworkTrial }>('/api/network/wifi/country', {
    country
  });
}
// Wi-Fi 5 / Wi-Fi 6 of the AIC8801 (off by default: its Wi-Fi 6 links stall).
// supported: this device has that chip. active: what the loaded driver runs
// with (missing while it is not loaded).
export type WifiStandards = {
  supported: boolean;
  wifi5: boolean;
  wifi6: boolean;
  active?: { wifi5: boolean; wifi6: boolean };
};
export function getWifiStandards() {
  return http.get<WifiStandards>('/api/network/wifi/standards');
}
export function setWifiStandards(wifi5: boolean, wifi6: boolean) {
  // A trial when the request came over Wi-Fi and the driver reloads.
  return http.post<WifiStandards & { trial?: NetworkTrial }>('/api/network/wifi/standards', {
    wifi5,
    wifi6
  });
}
export function scanWifi(band: WifiBand | 'all' = 'all') {
  return http.get<WifiNetwork[]>('/api/network/wifi/scan', { band });
}
export function configureWifi(profile: WifiProfile) {
  return http.post('/api/network/wifi/configure', profile, { sensitive: true });
}

export type FilterRule = {
  chain: 'input' | 'forward' | 'output';
  action: 'accept' | 'drop';
  protocol: 'any' | 'tcp' | 'udp';
  source: string;
  destination: string;
  interface: string;
  port: number;
  enabled: boolean;
};

export type FirewallConfig = { enabled: boolean; rules: FilterRule[]; serviceSources: string[] };
export type FirewallServiceRule = {
  service: string;
  protocol: 'tcp' | 'udp';
  destination: string;
  port: number;
  family: 4 | 6;
  // those of its own, when it does not follow the list of the automatic rules
  sources: string[];
};

export function getFirewallServices() {
  return http.get<{ rules: FirewallServiceRule[]; sources: string[]; failed: boolean }>(
    '/api/network/firewall/services'
  );
}

export type FirewallManagement = { source: string; port: number };

export function getFirewall() {
  return http.get<{
    config: FirewallConfig;
    peer: string;
    recovery: boolean;
    management: FirewallManagement | null;
  }>('/api/network/firewall');
}

export function getActiveFirewallRules() {
  return http.get<{ rules: string | null }>('/api/network/firewall/active');
}

export function stageFirewall(config: FirewallConfig) {
  return http.post<{ trial: NetworkTrial }>('/api/network/firewall', config);
}

export function activateFirewall(token: string) {
  return http.post('/api/network/firewall/apply', token, {
    headers: { 'Content-Type': 'text/plain' },
    sensitive: true
  });
}
