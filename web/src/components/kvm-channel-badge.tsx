import clsx from 'clsx';
import { useAtomValue } from 'jotai';
import { TriangleAlertIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import {
  channelSure,
  channelTitle,
  colorOf,
  kvmSwitchAtom,
  shownChannel
} from '@/lib/kvm-switch.ts';

// Whose screen this is while a KVM switch is in use: the connected channel's mark, number and name. Nothing
// while the switch is off or the channel is not known. Something on the page keeps the state current
// (useKvmSwitch).
export const KvmChannelBadge = ({ className }: { className?: string }) => {
  const { t } = useTranslation();
  const status = useAtomValue(kvmSwitchAtom);
  if (!status?.enabled) return null;
  const channel = shownChannel(status);
  if (!channel) return null;
  const color = colorOf(status, channel);
  const sure = channelSure(status, channel);
  return (
    <span
      className={clsx(
        'text-fg inline-flex items-center gap-1.5 rounded-full border px-2.5 py-0.5 align-middle text-xs font-medium whitespace-nowrap',
        className
      )}
      style={{ borderColor: `${color}66`, background: `${color}22` }}
      title={sure ? undefined : t('settings.kvmSwitch.unconfirmed')}
    >
      <span
        aria-hidden="true"
        className="size-2 shrink-0 rounded-full"
        style={{ background: color }}
      />
      {channelTitle(status, channel)}
      {!sure && <TriangleAlertIcon size={12} className="text-warning" aria-hidden="true" />}
    </span>
  );
};
