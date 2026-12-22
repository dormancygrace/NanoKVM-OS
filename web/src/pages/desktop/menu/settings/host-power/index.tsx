import { useTranslation } from 'react-i18next';

import { Panel, SettingsSection } from '@/components/ui/settings.tsx';

import { Atx } from '../device/atx.tsx';

// Settings > Computer > Power: the device's ATX connection to the computer,
// which presses its power and reset buttons and reads its LEDs. The power of
// the device itself is System > Device.
export const HostPowerPage = () => {
  const { t } = useTranslation();
  return (
    <SettingsSection
      title={t('settings.device.atx.title')}
      description={t('settings.hostPower.description')}
    >
      <Panel>
        <Atx />
      </Panel>
    </SettingsSection>
  );
};
