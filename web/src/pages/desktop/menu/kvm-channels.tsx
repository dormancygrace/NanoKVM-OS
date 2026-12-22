import { useCallback, useEffect, useRef, useState } from 'react';
import { Divider, Dropdown, message } from 'antd';
import clsx from 'clsx';
import { CheckIcon, ChevronDownIcon, TriangleAlertIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { selectKvmChannel } from '@/api/kvm-switch.ts';
import type { KvmSwitchStatus } from '@/api/kvm-switch.ts';
import {
  channelSure,
  channelTitle,
  colorOf,
  shownChannel,
  useKvmSwitch
} from '@/lib/kvm-switch.ts';
import { confirmAction } from '@/components/ui/confirm.ts';

const offered = (status: KvmSwitchStatus, channel: number) =>
  channel >= 1 && channel <= status.channels && (status.channelEnabled[channel - 1] ?? true);

// The channels of the KVM switch in the console's toolbar: a list that shows the connected computer (its
// mark, number and name) and opens to choose another. Alt with the channel's digit does the same from the
// keyboard, and is then not sent to the computer. Nothing is shown while the switch is off.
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
          // (a switch that cannot say it followed: the screen asks which computer it shows)
          if (result?.needsConfirmation) return;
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

  // A change made with the switch's own buttons is said once, when it happens (not what was there when the
  // page opened).
  const manualAt = status?.manual?.at;
  const seenManual = useRef<string | null | undefined>(undefined);
  useEffect(() => {
    if (!status) return;
    const first = seenManual.current === undefined;
    const changed = (manualAt ?? null) !== seenManual.current;
    seenManual.current = manualAt ?? null;
    if (first || !changed || !status.manual) return;
    void message.warning(
      t('settings.kvmSwitch.manualToast', { name: channelTitle(status, status.manual.channel) })
    );
  }, [manualAt, status, t]);

  if (!status?.enabled) return null;

  const active = shownChannel(status);
  const sure = channelSure(status, active);
  const unusable = status.link === 'offline' || status.link === 'stopped';
  const disabled = unusable || status.switching !== '' || pending !== 0;
  const channels = Array.from({ length: status.channels }, (_, i) => i + 1).filter((n) =>
    offered(status, n)
  );
  const dot = (n: number) => (
    <span
      aria-hidden="true"
      className="size-2 shrink-0 rounded-full"
      style={{ background: colorOf(status, n) }}
    />
  );
  const tip = [
    t('settings.kvmSwitch.choose'),
    active > 0 && channelTitle(status, active),
    active > 0 && t(sure ? 'settings.kvmSwitch.tipConnected' : 'settings.kvmSwitch.tipUnconfirmed')
  ]
    .filter(Boolean)
    .join(' · ');

  return (
    <>
      <Divider type={vertical ? 'horizontal' : 'vertical'} className="shrink-0" />
      <Dropdown
        trigger={['click']}
        disabled={disabled}
        placement={vertical ? 'left' : 'bottom'}
        menu={{
          selectable: true,
          selectedKeys: active ? [String(active)] : [],
          onClick: ({ key }) => void choose(Number(key)),
          items: channels.map((n) => ({
            key: String(n),
            label: (
              <span className="flex min-w-44 items-center gap-2">
                {dot(n)}
                <span className="min-w-0 flex-1 truncate">{channelTitle(status, n)}</span>
                {active === n && <CheckIcon size={14} aria-hidden="true" />}
                <kbd className="text-fg-muted text-xs">Alt+{n}</kbd>
              </span>
            )
          }))
        }}
      >
        <button
          type="button"
          data-toolbar-control
          aria-label={tip}
          title={tip}
          disabled={disabled}
          className={clsx(
            'nanokvm-button-base rounded-control text-fg hover:bg-tint/10 flex h-[30px] shrink-0 cursor-pointer items-center gap-1.5 border bg-transparent px-2 text-sm font-medium',
            'disabled:cursor-not-allowed disabled:opacity-60',
            pending !== 0 && 'animate-pulse'
          )}
          style={{ borderColor: active ? colorOf(status, active) : undefined }}
        >
          {active > 0 ? dot(active) : null}
          {vertical ? (
            <span className="tabular-nums">{active || '?'}</span>
          ) : (
            <span className="max-w-40 truncate">{active ? channelTitle(status, active) : '?'}</span>
          )}
          {!sure && active > 0 && (
            <TriangleAlertIcon size={13} className="text-warning" aria-hidden="true" />
          )}
          {!vertical && <ChevronDownIcon size={13} className="opacity-60" aria-hidden="true" />}
        </button>
      </Dropdown>
    </>
  );
};
