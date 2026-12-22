import { useEffect, useState, useSyncExternalStore } from 'react';
import { Radio } from 'antd';
import { useAtomValue, useSetAtom } from 'jotai';
import { useTranslation } from 'react-i18next';

import { setHostOs } from '@/api/hid.ts';
import { refreshLiveStatus } from '@/lib/live-status.ts';
import { takeLegacyMacLayout } from '@/lib/localstorage.ts';
import { showRequestError } from '@/lib/show-request-error.ts';
import { client } from '@/lib/websocket.ts';
import { hostOsAtom, keyboardLockAtom, type HostOs } from '@/jotai/keyboard.ts';
import { AppleIcon, LinuxIcon, WindowsIcon } from '@/components/icons/host-os.tsx';
import { MenuSubmenu } from '@/components/menu-item.tsx';
import { MenuRow } from '@/components/ui/menu.tsx';

const systems = {
  win: { name: 'Windows', Icon: WindowsIcon },
  linux: { name: 'Linux', Icon: LinuxIcon },
  mac: { name: 'macOS', Icon: AppleIcon }
};
const options: HostOs[] = ['win', 'linux', 'mac'];

// Which system the computer runs, a row of the keyboard menu: it decides what
// the special keys and the shortcuts send. The same setting is on Settings >
// Computer > Keyboard and mouse.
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
  // The submenu can disappear without a close event when control is lost.
  useEffect(() => {
    if (!controlEnabled) return;
    return () => setKeyboardLock({ source: 'host-os', locked: false });
  }, [controlEnabled, setKeyboardLock]);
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
    <MenuSubmenu
      title={label}
      popoverProps={{
        placement: 'rightTop',
        arrow: false,
        align: { offset: [14, 0] },
        onOpenChange: (open) => {
          setKeyboardLock({ source: 'host-os', locked: open });
          if (open) setLegacyMacHint(takeLegacyMacLayout());
        }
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
                  <option.Icon size="1em" className="mr-2 inline-block align-[-0.125em]" />
                  {option.name}
                </Radio>
              );
            })}
          </Radio.Group>
        </div>
      }
    >
      <MenuRow icon={<Icon size={18} />} detail={name}>
        {label}
      </MenuRow>
    </MenuSubmenu>
  );
}
