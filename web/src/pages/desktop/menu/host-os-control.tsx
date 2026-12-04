import { useState, useSyncExternalStore } from 'react';
import { AppleOutlined, LinuxOutlined, WindowsOutlined } from '@ant-design/icons';
import { Radio } from 'antd';
import { useAtomValue, useSetAtom } from 'jotai';
import { useTranslation } from 'react-i18next';

import { setHostOs } from '@/api/hid.ts';
import { refreshLiveStatus } from '@/lib/live-status.ts';
import { takeLegacyMacLayout } from '@/lib/localstorage.ts';
import { showRequestError } from '@/lib/show-request-error.ts';
import { client } from '@/lib/websocket.ts';
import { hostOsAtom, keyboardLockAtom, type HostOs } from '@/jotai/keyboard.ts';
import { MenuItem } from '@/components/menu-item.tsx';

const systems = {
  win: { name: 'Windows', Icon: WindowsOutlined },
  linux: { name: 'Linux', Icon: LinuxOutlined },
  mac: { name: 'macOS', Icon: AppleOutlined }
};
const options: HostOs[] = ['win', 'linux', 'mac'];

export function HostOsControl() {
  const { t } = useTranslation();
  const system = useAtomValue(hostOsAtom);
  const [saving, setSaving] = useState(false);
  const [legacyMacHint, setLegacyMacHint] = useState(false);
  const setKeyboardLock = useSetAtom(keyboardLockAtom);
  const controlEnabled = useSyncExternalStore(
    client.subscribeControlStatus,
    client.getControlEnabled
  );
  if (!controlEnabled) return null;

  const { name, Icon } = systems[system];
  const label = t('keyboard.hostOs');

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
    <MenuItem
      title={label + ' · ' + name}
      icon={<Icon className="text-lg" />}
      onOpenChange={(open) => {
        setKeyboardLock({ source: 'host-os', locked: open });
        if (open) setLegacyMacHint(takeLegacyMacLayout());
      }}
      content={
        <div>
          {legacyMacHint && system === 'win' && (
            <p className="text-fg-muted mb-2 max-w-60 text-xs">{t('keyboard.hostOsLegacyMac')}</p>
          )}
          <Radio.Group
            aria-label={label}
            className="flex flex-col gap-2 p-1"
            value={system}
            disabled={saving}
            onChange={(event) => select(event.target.value as HostOs)}
          >
            {options.map((value) => {
              const option = systems[value];
              return (
                <Radio key={value} value={value}>
                  <option.Icon className="mr-2" aria-hidden="true" />
                  {option.name}
                </Radio>
              );
            })}
          </Radio.Group>
        </div>
      }
    />
  );
}
