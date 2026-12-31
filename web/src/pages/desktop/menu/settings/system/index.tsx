import { useTranslation } from 'react-i18next';

import { SettingsSection } from '@/components/ui/settings.tsx';

import { CPUFrequency } from '../device/advanced/cpu-frequency.tsx';
import { Oled } from '../device/oled.tsx';
import { Memory } from '../memory/index.tsx';
import { DevicePower } from './shutdown.tsx';
import { StorageHealth } from './storage.tsx';

// Settings > System > Device: the device's own screen, how fast it runs and
// what it has of memory and storage, and its power. What it does to the computer (the
// ATX buttons) is Computer > Power.
export const System = ({ open }: { open: (page: string) => void }) => {
  const { t } = useTranslation();
  return (
    <div className="space-y-6">
      <Oled open={open} />
      <SettingsSection title={t('settings.system.performance')}>
        <CPUFrequency />
        <Memory />
      </SettingsSection>
      <StorageHealth />
      <DevicePower />
    </div>
  );
};
