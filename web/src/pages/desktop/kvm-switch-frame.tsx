import { Spin } from 'antd';
import { useAtomValue } from 'jotai';
import { useTranslation } from 'react-i18next';

import { colorOf, kvmSwitchAtom, shownChannel } from '@/lib/kvm-switch.ts';

// Around the remote screen while a KVM switch is in use: a frame in the colour of the connected channel, so
// that it is seen at a glance whose screen this is, and a notice while the computers are being switched (no
// input is taken then).
export const KvmSwitchFrame = () => {
  const { t } = useTranslation();
  const status = useAtomValue(kvmSwitchAtom);
  if (!status?.enabled) return null;

  const channel = shownChannel(status);
  const target = status.requested || channel;
  const name = (n: number) => status.names[n - 1] || t('settings.kvmSwitch.channel', { n });

  return (
    <>
      {channel > 0 && (
        <div
          aria-hidden="true"
          data-kvm-channel={channel}
          className="pointer-events-none absolute inset-0 z-20 border-[3px]"
          style={{ borderColor: colorOf(status, channel) }}
        />
      )}
      {status.switching !== '' && (
        <div
          role="status"
          className="absolute inset-0 z-30 flex items-center justify-center bg-black/70"
        >
          <div className="bg-panel border-line rounded-panel flex items-center gap-3 border px-5 py-4 shadow-lg">
            <Spin />
            <div>
              {target > 0 && (
                <div className="text-fg flex items-center gap-2 text-sm font-medium">
                  <span
                    aria-hidden="true"
                    className="size-2.5 rounded-full"
                    style={{ background: colorOf(status, target) }}
                  />
                  {t('settings.kvmSwitch.switchingTo', { name: name(target) })}
                </div>
              )}
              <div className="text-fg-muted text-xs">
                {t(`settings.kvmSwitch.phases.${status.switching}`, {
                  defaultValue: status.switching
                })}
              </div>
            </div>
          </div>
        </div>
      )}
    </>
  );
};
