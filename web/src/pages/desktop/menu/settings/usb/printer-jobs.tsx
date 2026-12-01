import { useCallback, useEffect, useState } from 'react';
import { Alert, Button } from 'antd';
import { useTranslation } from 'react-i18next';

import { http } from '@/lib/http.ts';
import { getBaseUrl } from '@/lib/service.ts';
import { confirmAction } from '@/components/ui/confirm.ts';
import { Panel } from '@/components/ui/settings.tsx';

const jobsUrl = '/api/vm/usb/printer/jobs';
type Queue = { jobs: { name: string; size: number }[]; problem: string };

export const PrinterJobs = ({ enabled }: { enabled: boolean }) => {
  const { t } = useTranslation();
  const [queue, setQueue] = useState<Queue>();
  const [failed, setFailed] = useState(false);
  const key = 'settings.usb.printJobs.';
  const files = 'settings.usb.userDisk.files.';
  const refresh = useCallback(async () => {
    try {
      const response = await http.get<Queue>(jobsUrl);
      if (response.code !== 0) throw new Error(response.msg);
      setQueue(response.data);
      setFailed(false);
    } catch {
      setFailed(true);
    }
  }, []);
  useEffect(() => {
    void refresh();
  }, [refresh, enabled]);

  async function remove(name: string) {
    if (
      !(await confirmAction({
        title: t(files + 'deleteTitle'),
        content: t(files + 'deleteConfirm', { name }),
        danger: true
      }))
    )
      return;
    try {
      const response = await http.delete(jobsUrl + '/' + name);
      if (response.code !== 0) throw new Error(response.msg);
      await refresh();
    } catch {
      setFailed(true);
    }
  }

  if (!enabled && !queue?.jobs.length && !failed && !queue?.problem) return null;
  return (
    <Panel>
      <div className="flex items-center justify-between gap-3">
        <strong>{t(key + 'title')}</strong>
        <Button size="small" onClick={() => void refresh()}>
          {t(files + 'refresh')}
        </Button>
      </div>
      {enabled && (
        <p className="text-fg-muted my-2 text-sm">
          {t(key + 'setup')}{' '}
          <a href="/nanokvm-postscript.ppd" download>
            {t(key + 'driver')}
          </a>
        </p>
      )}
      {failed && <Alert type="error" message={t(key + 'storage')} />}
      {queue?.problem && <Alert type="warning" message={t(key + queue.problem)} />}
      {queue && !queue.jobs.length && <p className="text-fg-muted text-sm">{t(key + 'empty')}</p>}
      {queue?.jobs.map(({ name, size }) => (
        <div key={name} className="mt-2 flex flex-wrap items-center gap-3 text-sm">
          <a href={getBaseUrl('http') + jobsUrl + '/' + name} download={name}>
            {name}
          </a>
          <span className="text-fg-muted">{Math.ceil(size / 1024)} KiB</span>
          <Button size="small" onClick={() => void remove(name)}>
            {t(files + 'delete')}
          </Button>
        </div>
      ))}
    </Panel>
  );
};
