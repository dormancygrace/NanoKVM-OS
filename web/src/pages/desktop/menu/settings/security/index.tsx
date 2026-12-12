import { SettingsSection } from '@/components/ui/settings.tsx';

import { BannerStyleSetting } from '../device/ssh-banner.tsx';
import { Ssh } from '../device/ssh.tsx';
import { Tls } from '../network/tls.tsx';
import { IdleLimit } from './idle.tsx';

// Access to the device: SSH (with the banner of its sessions) first, then
// HTTPS with its certificate, then the sign-out after inactivity.
export const Security = () => {
  return (
    <div className="space-y-6">
      <SettingsSection>
        <Ssh />
        <BannerStyleSetting />
      </SettingsSection>
      <SettingsSection>
        <Tls />
      </SettingsSection>
      <IdleLimit />
    </div>
  );
};
