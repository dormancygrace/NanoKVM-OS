import { useCallback, useEffect, useRef, useState } from 'react';
import { Divider, message } from 'antd';
import clsx from 'clsx';
import { useTranslation } from 'react-i18next';

import { selectKvmChannel } from '@/api/kvm-switch.ts';
import type { KvmSwitchStatus } from '@/api/kvm-switch.ts';
import { channelColor, shownChannel, useKvmSwitch } from '@/lib/kvm-switch.ts';
import { MenuTooltip } from '@/components/menu-tooltip.tsx';
import { confirmAction } from '@/components/ui/confirm.ts';

const offered = (status: KvmSwitchStatus, channel: number) =>
  channel >= 1 && channel <= status.channels && (status.channelEnabled[channel - 1] ?? true);

// The channels of the KVM switch in the console's toolbar: one button for each computer, the connected one
// filled with its colour. Alt with the channel's digit does the same from the keyboard, and is then not sent
// to the computer. Nothing is shown while the switch is off.
export const KvmChannels = ({ vertical = false }: { vertical?: boolean }) => {
  const { t } = useTranslation();
  const { status, load, adopt } = useKvmSwitch();
  const [pending, setPending] = useState(0);
  const busy = useRef(false);
  const latest = useRef(status);
  latest.current = status;

  const choose = useCallback(
    async (channel: number, force = false) => {
      const current = latest.current;
      if (!current || busy.current || current.switching !== '') return;
      if (!offered(current, channel)) return;
      busy.current = true;
      setPending(channel);
      // Shown at once: the server's own word of each step follows, and replaces this.
      adopt({ ...current, switching: 'releasing', requested: channel });
      let retry = false;
      try {
        const rsp = await selectKvmChannel(channel, force);
        if (rsp.code === 0) {
          adopt(rsp.data);
          const result = rsp.data.result;
          if (result && !result.confirmed && !current.confirms)
            void message.info(t('settings.kvmSwitch.notConfirmed'));
          else if (result && !result.usbReady)
            void message.warning(t('settings.kvmSwitch.usbNotReady'));
        } else if (!force && rsp.msg?.includes('released')) {
          // The keys held on the computer that is being left could not be lifted: the person decides.
          adopt(current);
          retry = await confirmAction({
            title: t('settings.kvmSwitch.forceQuestion'),
            content: rsp.msg,
            okText: t('settings.hidBackend.force'),
            danger: true
          });
        } else {
          void message.error(rsp.msg || t('settings.kvmSwitch.failed'));
          void load();
        }
      } catch {
        void message.error(t('settings.kvmSwitch.failed'));
        void load();
      } finally {
        busy.current = false;
        setPending(0);
      }
      if (retry) void choose(channel, true);
    },
    [adopt, load, t]
  );

  const enabled = status?.enabled ?? false;
  useEffect(() => {
    if (!enabled) return;
    // Before the console's own handler (on document), which would send the digit to the computer.
    const onKeyDown = (event: KeyboardEvent) => {
      if (!event.altKey || event.ctrlKey || event.metaKey || event.shiftKey) return;
      const match = /^(?:Digit|Numpad)([1-8])$/.exec(event.code);
      if (!match || !latest.current || !offered(latest.current, Number(match[1]))) return;
      event.preventDefault();
      event.stopImmediatePropagation();
      if (!event.repeat) void choose(Number(match[1]));
    };
    window.addEventListener('keydown', onKeyDown, true);
    return () => window.removeEventListener('keydown', onKeyDown, true);
  }, [enabled, choose]);

  if (!status?.enabled) return null;

  const active = shownChannel(status);
  const unusable = status.link === 'offline' || status.link === 'stopped';
  const channels = Array.from({ length: status.channels }, (_, i) => i + 1).filter((n) =>
    offered(status, n)
  );

  return (
    <>
      <Divider type={vertical ? 'horizontal' : 'vertical'} className="shrink-0" />
      <div
        role="group"
        aria-label={t('settings.kvmSwitch.toolbar')}
        className={clsx('flex shrink-0 items-center gap-1', vertical && 'flex-col')}
      >
        {channels.map((n) => {
          const isActive = active === n;
          const name = status.names[n - 1];
          const label = [
            t('settings.kvmSwitch.channel', { n }),
            name,
            isActive &&
              t(
                status.confirmed && status.channel === n
                  ? 'settings.kvmSwitch.tipConnected'
                  : 'settings.kvmSwitch.tipUnconfirmed'
              ),
            `Alt+${n}`
          ]
            .filter(Boolean)
            .join(' · ');
          return (
            <MenuTooltip key={n} title={label}>
              <button
                type="button"
                data-toolbar-control
                aria-label={label}
                aria-pressed={isActive}
                disabled={unusable || status.switching !== '' || pending !== 0}
                className={clsx(
                  'nanokvm-button-base rounded-control flex h-[30px] min-w-[38px] items-center justify-center gap-1.5 border px-2 text-sm font-medium tabular-nums transition-colors',
                  'disabled:cursor-not-allowed disabled:opacity-60',
                  pending === n && 'animate-pulse',
                  isActive
                    ? 'text-white'
                    : 'border-line text-fg hover:bg-tint/10 cursor-pointer bg-transparent'
                )}
                style={
                  isActive
                    ? { background: channelColor(n), borderColor: channelColor(n) }
                    : undefined
                }
                onClick={() => void choose(n)}
              >
                <span
                  aria-hidden="true"
                  className="size-2 shrink-0 rounded-full"
                  style={{ background: isActive ? '#fff' : channelColor(n) }}
                />
                {n}
              </button>
            </MenuTooltip>
          );
        })}
      </div>
    </>
  );
};
