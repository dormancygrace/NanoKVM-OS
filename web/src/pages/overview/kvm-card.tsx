import clsx from 'clsx';
import { ChevronRightIcon, TriangleAlertIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import {
  channelOffered,
  channelSure,
  channelTitle,
  colorOf,
  shownChannel
} from '@/lib/kvm-switch.ts';
import { useKvmChannelChoice } from '@/hooks/useKvmChannelChoice.ts';
import { useOpenConsole } from '@/hooks/useOpenConsole.ts';
import { Panel, StatusBadge } from '@/components/ui/settings.tsx';

// The computers behind a KVM switch, each a way into the console: the one on the screen opens it at once,
// another is asked of the switch first, and the console opens while the switch changes (it shows the change
// and takes no input until the switch says it followed). Nothing while the switch is off.
export const KvmSwitchCard = ({ locked, className }: { locked: boolean; className?: string }) => {
  const { t } = useTranslation();
  const openConsole = useOpenConsole();
  const { status, choose, pending } = useKvmChannelChoice();
  if (!status?.enabled) return null;

  const active = shownChannel(status);
  const sure = channelSure(status, active);
  const unusable = status.link === 'offline' || status.link === 'stopped';
  const busy = status.switching !== '' || pending !== 0;
  const channels = Array.from({ length: status.channels }, (_, i) => i + 1).filter((n) =>
    channelOffered(status, n)
  );

  function open(channel: number) {
    if (channel !== active) void choose(channel);
    openConsole();
  }

  return (
    <Panel className={clsx('flex flex-col gap-3', className)}>
      <div className="flex items-center justify-between gap-3">
        <span className="text-fg text-sm font-medium">{t('settings.kvmSwitch.menu')}</span>
        {unusable && (
          <StatusBadge tone="danger">
            {t(`settings.kvmSwitch.links.${status.link}`, { defaultValue: status.link })}
          </StatusBadge>
        )}
      </div>
      <div className="flex flex-col gap-1.5">
        {channels.map((n) => {
          const shown = n === active;
          const hint = t(shown ? 'overview.kvm.open' : 'overview.kvm.switchAndOpen');
          return (
            <button
              key={n}
              type="button"
              // The computer on the screen is reached whatever the switch says.
              disabled={locked || (!shown && (unusable || busy))}
              title={hint}
              aria-label={`${channelTitle(status, n)}: ${hint}`}
              aria-current={shown ? 'true' : undefined}
              className={clsx(
                'border-line text-fg hover:bg-tint/10 flex min-h-10 w-full cursor-pointer items-center gap-2.5 rounded-lg border bg-transparent px-3 text-left text-sm',
                'disabled:cursor-not-allowed disabled:opacity-50',
                pending === n && 'animate-pulse'
              )}
              onClick={() => open(n)}
            >
              <span
                aria-hidden="true"
                className="h-5 w-1 shrink-0 rounded-full"
                style={{ background: colorOf(status, n) }}
              />
              <span className="min-w-0 flex-1 truncate">{channelTitle(status, n)}</span>
              {shown && (
                <span className="text-fg-muted inline-flex shrink-0 items-center gap-1 text-xs">
                  {!sure && <TriangleAlertIcon size={12} className="text-warning" aria-hidden />}
                  {t(sure ? 'overview.kvm.onScreen' : 'overview.kvm.onScreenUnconfirmed')}
                </span>
              )}
              <ChevronRightIcon size={14} className="text-fg-muted shrink-0" aria-hidden />
            </button>
          );
        })}
      </div>
    </Panel>
  );
};
