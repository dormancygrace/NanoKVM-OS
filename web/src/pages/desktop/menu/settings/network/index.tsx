import { SettingsSection } from '@/components/ui/settings.tsx';

import { Bluetooth } from './bluetooth.tsx';
import { DNS } from './dns.tsx';
import { EthernetGatewayCheck } from './ethernet-gateway-check.tsx';
import { Ethernet } from './ethernet.tsx';
import { Firewall } from './firewall.tsx';
import { Gateway } from './gateway.tsx';
import { NetworkInformation } from './information.tsx';
import { Mdns } from './mdns';
import { WebRTCServers } from './webrtc-servers.tsx';
import { Wifi } from './wifi.tsx';

export const Network = () => (
  <div className="space-y-6">
    <SettingsSection>
      <NetworkInformation />
    </SettingsSection>
    <Gateway />
    <DNS />
    <Firewall />
    <SettingsSection>
      <Mdns />
    </SettingsSection>
  </div>
);

export const WifiSettings = () => <Wifi />;

export const EthernetSettings = () => (
  <div className="space-y-6">
    <Ethernet />
    <EthernetGatewayCheck />
  </div>
);

export const BluetoothSettings = () => <Bluetooth />;

export const WebRTCSettings = () => <WebRTCServers />;
