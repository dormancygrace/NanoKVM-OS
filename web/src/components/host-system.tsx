import type { ReactNode } from 'react';
import { useTranslation } from 'react-i18next';

import { memorySize, systemModel, uptimeParts, type HostSystem } from '@/lib/host-sensors.ts';

const Line = ({ label, children }: { label: string; children: ReactNode }) => (
  <div className="border-line flex break-inside-avoid justify-between gap-3 border-t py-1.5 text-sm first:border-t-0">
    <dt className="text-fg-muted shrink-0">{label}</dt>
    <dd className="m-0 min-w-0 text-right wrap-break-word">{children}</dd>
  </div>
);

// What the computer is, as its sensors agent read it, a line each; only the
// parts the agent sent. fresh: the report is current, so the time since the
// system started still holds. Rendered inside a <dl>.
export const HostSystemLines = ({ system, fresh }: { system?: HostSystem; fresh: boolean }) => {
  const { t } = useTranslation();
  if (!system) return null;
  const model = systemModel(system);
  const uptime = fresh ? uptimeParts(system.uptime) : undefined;
  const processor = [
    system.cpu,
    system.cores && system.threads
      ? t('overview.host.cores', { cores: system.cores, threads: system.threads })
      : undefined
  ].filter(Boolean);
  return (
    <>
      {model && <Line label={t('overview.host.model')}>{model}</Line>}
      {system.board && <Line label={t('overview.host.board')}>{system.board}</Line>}
      {system.bios && <Line label={t('overview.host.firmware')}>{system.bios}</Line>}
      {processor.length > 0 && (
        <Line label={t('overview.host.processor')}>
          {processor.map((part, index) => (
            <span key={index} className="block">
              {part}
            </span>
          ))}
        </Line>
      )}
      {!!system.memory && <Line label={t('dashboard.memory')}>{memorySize(system.memory)}</Line>}
      {uptime && <Line label={t('dashboard.uptime')}>{t('dashboard.duration', uptime)}</Line>}
      {!!system.addresses?.length && (
        <Line label={t('overview.host.addresses')}>
          {system.addresses.map((address) => (
            <span key={address} className="block tabular-nums">
              {address}
            </span>
          ))}
        </Line>
      )}
      {system.serial && <Line label={t('overview.host.serial')}>{system.serial}</Line>}
    </>
  );
};
