import { useEffect, useState } from 'react';
import { Button } from 'antd';
import { useSetAtom } from 'jotai';
import { useTranslation } from 'react-i18next';

import { subscribeLiveStatus } from '@/lib/live-status.ts';
import { settingsRequestAtom } from '@/jotai/settings.ts';
import { Panel, SettingRow, StatusBadge } from '@/components/ui/settings.tsx';

import { HdmiAudio } from './hdmi-audio.tsx';

// Settings > Computer > Sound: the ways the computer's sound reaches the
// console. Over HDMI where the device's receiver captures audio (the Pro),
// and over USB, as a sound card that is a function of the USB gadget: it is
// switched on with the gadget's other functions, so this page says whether
// it is there and leads to them.
export const SoundPage = () => {
  const { t } = useTranslation();
  const openSettings = useSetAtom(settingsRequestAtom);
  const [usb, setUsb] = useState<boolean>();
  useEffect(
    () =>
      subscribeLiveStatus((live) => {
        if (live) setUsb(Boolean(live.audio.audio));
      }),
    []
  );

  return (
    <Panel className="space-y-4">
      <HdmiAudio />
      <SettingRow
        label={t('settings.sound.usb')}
        description={
          <span className="space-y-1">
            <span className="block">{t('settings.sound.usbDescription')}</span>
            {usb !== undefined && (
              <span className="block" aria-live="polite">
                <StatusBadge tone={usb ? 'success' : 'neutral'}>
                  {t(usb ? 'settings.sound.usbOn' : 'settings.sound.usbOff')}
                </StatusBadge>
              </span>
            )}
          </span>
        }
      >
        <Button onClick={() => openSettings('usb-composition')}>
          {t('settings.sound.usbOpen')}
        </Button>
      </SettingRow>
    </Panel>
  );
};
