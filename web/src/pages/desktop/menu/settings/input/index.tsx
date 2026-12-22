import { useState } from 'react';
import { Button, message, Select } from 'antd';
import { useAtomValue } from 'jotai';
import { useTranslation } from 'react-i18next';

import { setHostOs } from '@/api/hid.ts';
import { refreshLiveStatus } from '@/lib/live-status.ts';
import { showRequestError } from '@/lib/show-request-error.ts';
import { hostOsAtom, type HostOs } from '@/jotai/keyboard.ts';
import { useUsbInput } from '@/hooks/useUsbInput.ts';
import { AppleIcon, LinuxIcon, WindowsIcon } from '@/components/icons/host-os.tsx';
import { Panel, SettingRow, SettingsSection } from '@/components/ui/settings.tsx';

import { MouseJiggler } from '../device/mouse-jiggler.tsx';
import { HidBackend } from './hid-backend.tsx';
import { useHidForm } from './hid-form.ts';

const systems: { value: HostOs; name: string; Icon: typeof WindowsIcon }[] = [
  { value: 'win', name: 'Windows', Icon: WindowsIcon },
  { value: 'linux', name: 'Linux', Icon: LinuxIcon },
  { value: 'mac', name: 'macOS', Icon: AppleIcon }
];

// Which system the computer runs: it decides what the special keys and the
// shortcuts of the toolbar send. One setting of the device, the same in every
// browser.
const HostSystem = () => {
  const { t } = useTranslation();
  const system = useAtomValue(hostOsAtom);
  const [saving, setSaving] = useState(false);

  async function select(os: HostOs) {
    setSaving(true);
    try {
      const rsp = await setHostOs(os);
      if (rsp.code !== 0) showRequestError(rsp);
      else await refreshLiveStatus({ force: true });
    } catch (error) {
      showRequestError(error);
    } finally {
      setSaving(false);
    }
  }

  return (
    <SettingRow
      label={t('keyboard.hostOs')}
      description={t('settings.input.hostOsDescription')}
      htmlFor="input-host-os"
    >
      <Select
        id="input-host-os"
        aria-describedby="input-host-os-description"
        style={{ width: 180 }}
        value={system}
        loading={saving}
        disabled={saving}
        onChange={(value: HostOs) => void select(value)}
        options={systems.map(({ value, name, Icon }) => ({
          value,
          label: (
            <span className="inline-flex items-center gap-2">
              <Icon size="1em" />
              {name}
            </span>
          )
        }))}
      />
    </SettingRow>
  );
};

// Settings > Computer > Keyboard and mouse: what carries the input to the
// computer (the USB gadget, or a CH9329 on a serial port), which system the
// computer runs, and the mouse jiggler. The gadget's own functions are USB >
// Mode; a KVM switch in front of the device is its own page.
export const InputPage = () => {
  const { t } = useTranslation();
  const hid = useHidForm();
  // the applied state of the input, and the system of the computer
  const input = useUsbInput();
  const [applying, setApplying] = useState(false);

  async function apply(force = false) {
    if (applying) return;
    setApplying(true);
    try {
      if ((await hid.save({ force })) === 'saved') {
        void message.success(t('settings.kvmSwitch.applied'));
      }
    } finally {
      setApplying(false);
    }
  }

  const busy = applying || hid.busy;
  return (
    <div className="space-y-6">
      <SettingsSection
        title={t('settings.input.transport')}
        description={t('settings.input.transportDescription')}
      >
        <HidBackend form={hid} disabled={applying} />
        {hid.status && (
          <div className="flex items-center gap-3">
            <Button
              type="primary"
              loading={busy}
              disabled={!hid.dirty}
              onClick={() => void apply()}
            >
              {t('settings.kvmSwitch.apply')}
            </Button>
            <Button disabled={busy || !hid.dirty} onClick={hid.reset}>
              {t('settings.kvmSwitch.cancel')}
            </Button>
            {hid.canForce && (
              <Button danger disabled={busy} onClick={() => void apply(true)}>
                {t('settings.hidBackend.force')}
              </Button>
            )}
          </div>
        )}
      </SettingsSection>
      <SettingsSection title={t('settings.input.computer')}>
        <Panel className="space-y-4">
          <HostSystem />
          {(input.relative || input.absolute) && <MouseJiggler />}
        </Panel>
      </SettingsSection>
    </div>
  );
};
