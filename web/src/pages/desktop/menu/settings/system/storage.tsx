import { useCallback, useEffect, useState } from 'react';
import { Alert, Button, Progress } from 'antd';
import { useTranslation } from 'react-i18next';

import * as api from '@/api/storage-health.ts';
import { showRequestError } from '@/lib/show-request-error.ts';
import { readWhileVisible } from '@/lib/visible-poll.ts';
import { useOrder } from '@/hooks/useOrder.ts';
import { confirmAction } from '@/components/ui/confirm.ts';
import { SettingsSection } from '@/components/ui/settings.tsx';

import { formatBytes } from '../file-text.ts';

const reasons = [
  'busy',
  'cardBusy',
  'ejected',
  'gone',
  'space',
  'readOnly',
  'unavailable',
  'shared',
  'canceled',
  'io'
];
const megabits = (value: number) => (value / 1e6).toFixed(value < 1e7 ? 1 : 0);

// The device's disks: what they are, how worn an eMMC is, their speed and
// whether every sector can be read.
export const StorageHealth = () => {
  const { t } = useTranslation();
  const [state, setState] = useState<{ disks: api.StorageDisk[]; job: api.StorageJob }>();
  const [starting, setStarting] = useState('');
  const [error, setError] = useState<{ sequence: number; reason: string }>();
  const text = (key: string, options = {}) => t('settings.system.storage.' + key, options);
  const errorText = (reason: string) =>
    text('errors.' + (reasons.includes(reason) ? reason : 'io'));

  const order = useOrder();
  const read = useCallback(async () => {
    const question = order.ask();
    try {
      const rsp = await api.getStorageHealth();
      if (rsp.code === 0 && order.take(question)) setState(rsp.data);
    } catch {
      // The next read tells.
    }
  }, [order]);
  const running = !!state?.job.running;
  useEffect(() => {
    void read();
  }, [read]);
  // Slowly while no test runs: a card may come or go.
  useEffect(() => readWhileVisible(read, running ? 1000 : 5000), [running, read]);

  async function start(kind: 'speed' | 'check', disk: api.StorageDisk) {
    if (
      kind === 'check' &&
      !(await confirmAction({
        title: text('check'),
        content: text('checkHint', { size: formatBytes(disk.size) }),
        okText: text('check')
      }))
    )
      return;
    setStarting(kind + disk.name);
    setError(undefined);
    try {
      const rsp = await api.testStorage(kind, disk);
      if (rsp.code !== 0) setError({ sequence: disk.sequence, reason: rsp.msg });
    } catch (e) {
      showRequestError(e);
    }
    order.forget();
    await read();
    setStarting('');
  }

  function result(job: api.StorageJob) {
    if (job.kind === 'speed' && !job.reason)
      return text('result', { write: megabits(job.write), read: megabits(job.read) });
    if (job.bad)
      return text('bad', { count: job.bad }) + (job.done < job.total ? ' ' + text('rest') : '');
    return job.reason ? errorText(job.reason) : text('clean');
  }

  if (!state?.disks.length) return null;
  const { disks, job } = state;
  return (
    <SettingsSection title={text('title')}>
      {disks.map((disk) => {
        const life = Math.max(...disk.life);
        const mine = job.id > 0 && job.sequence === disk.sequence;
        const failed = !!job.bad || (!!job.reason && job.reason !== 'canceled');
        // Bits in a millisecond are kilobits in a second.
        const rate = job.elapsed > 1000 ? ((job.done * 8) / job.elapsed) * 1000 : 0;
        return (
          <div key={disk.name} className="flex flex-col gap-2">
            <div>
              <div className="text-fg">
                {disk.type === 'SD' ? t('settings.files.card.title') : disk.type} {disk.model},{' '}
                {formatBytes(disk.size)}
              </div>
              <div className="text-fg-muted text-xs">
                {[disk.system && text('system'), disk.date && text('made', { date: disk.date })]
                  .filter(Boolean)
                  .join(' · ')}
              </div>
              {life > 0 && (
                <div className="text-fg-muted text-xs">
                  {text('life', {
                    value:
                      life > 10
                        ? text('lifeOver')
                        : text('lifeRange', { from: (life - 1) * 10, to: life * 10 })
                  })}
                </div>
              )}
            </div>
            {disk.spare > 1 && (
              <Alert
                type={disk.spare === 2 ? 'warning' : 'error'}
                showIcon
                title={text('spare.' + disk.spare)}
              />
            )}
            {mine && job.running ? (
              <>
                <div className="text-sm">{text(job.phase || 'read')}</div>
                <Progress percent={Math.floor((job.done * 100) / job.total)} status="active" />
                <div className="flex items-center justify-between gap-3">
                  <span className="text-fg-muted text-xs">
                    {formatBytes(job.done)} / {formatBytes(job.total)}
                    {job.kind === 'check' &&
                      rate > 0 &&
                      ' · ' + t('settings.files.job.rate', { value: megabits(rate) })}
                  </span>
                  <Button onClick={() => void api.cancelStorageTest().catch(() => undefined)}>
                    {text('cancel')}
                  </Button>
                </div>
              </>
            ) : (
              <>
                <div className="flex flex-wrap gap-2">
                  {(disk.speed ? (['speed', 'check'] as const) : (['check'] as const)).map(
                    (kind) => (
                      <Button
                        key={kind}
                        disabled={running || !!starting}
                        loading={starting === kind + disk.name}
                        onClick={() => void start(kind, disk)}
                      >
                        {text(kind)}
                      </Button>
                    )
                  )}
                </div>
                {error?.sequence === disk.sequence ? (
                  <Alert type="error" showIcon title={errorText(error.reason)} />
                ) : (
                  mine && (
                    <Alert
                      type={failed ? 'error' : job.reason ? 'info' : 'success'}
                      showIcon
                      title={result(job)}
                    />
                  )
                )}
              </>
            )}
          </div>
        );
      })}
    </SettingsSection>
  );
};
