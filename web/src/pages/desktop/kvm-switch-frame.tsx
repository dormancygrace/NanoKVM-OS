import { useState } from 'react';
import { Button, message, Spin } from 'antd';
import { useAtom } from 'jotai';
import { TriangleAlertIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { confirmKvmChannel } from '@/api/kvm-switch.ts';
import { colorOf, kvmSwitchAtom, shownChannel } from '@/lib/kvm-switch.ts';

// Around the remote screen while a KVM switch is in use: a frame in the colour of the connected channel, so
// that it is seen at a glance whose screen this is, and a notice while the computers are being switched (no
// input is taken then). When the switch could not say which computer it connected, the input stays stopped and
// the person is asked which computer the screen shows.
export const KvmSwitchFrame = () => {
  const { t } = useTranslation();
  const [status, setStatus] = useAtom(kvmSwitchAtom);
  const [confirming, setConfirming] = useState(0);
  if (!status?.enabled) return null;

  // id: the question that was on the screen when the person answered.
  async function confirm(n: number, id: number) {
    if (confirming) return;
    setConfirming(n);
    try {
      const rsp = await confirmKvmChannel(n, id);
      if (rsp.code === 0)
        setStatus((previous) => ({
          ports: previous?.ports,
          outputs: previous?.outputs,
          ...rsp.data
        }));
      else void message.error(rsp.msg || t('settings.kvmSwitch.failed'));
    } catch {
      void message.error(t('settings.kvmSwitch.failed'));
    } finally {
      setConfirming(0);
    }
  }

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
      {status.inputHeld && status.switching === '' && (
        <div
          role="alertdialog"
          aria-label={t('settings.kvmSwitch.held.title')}
          className="absolute inset-x-0 top-16 z-30 flex justify-center px-4"
        >
          <div className="bg-panel border-line rounded-panel max-w-md border px-5 py-4 shadow-lg">
            <div className="text-fg flex items-center gap-2 text-sm font-medium">
              <TriangleAlertIcon size={16} className="text-warning" aria-hidden="true" />
              {t('settings.kvmSwitch.held.title')}
            </div>
            <p className="text-fg-muted mt-1 mb-3 text-xs">
              {t(
                status.confirms
                  ? 'settings.kvmSwitch.held.noReport'
                  : 'settings.kvmSwitch.held.silentVariant'
              )}{' '}
              {t('settings.kvmSwitch.held.which')}
            </p>
            <div className="flex flex-wrap gap-2">
              {status.names.map((_, index) => {
                const n = index + 1;
                if (status.channelEnabled?.[index] === false) return null;
                return (
                  <Button
                    key={n}
                    size="small"
                    type={n === status.pending ? 'primary' : 'default'}
                    loading={confirming === n}
                    disabled={confirming !== 0 && confirming !== n}
                    onClick={() => void confirm(n, status.pendingId ?? 0)}
                  >
                    <span
                      aria-hidden="true"
                      className="mr-1.5 inline-block size-2 rounded-full"
                      style={{ background: colorOf(status, n) }}
                    />
                    {n} · {name(n)}
                  </Button>
                );
              })}
            </div>
          </div>
        </div>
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
