import { useCallback, useEffect, useState } from 'react';
import { Alert, Button } from 'antd';
import { useAtomValue } from 'jotai';
import { useTranslation } from 'react-i18next';

import { http } from '@/lib/http.ts';
import { getBaseUrl } from '@/lib/service.ts';
import { printReceiverAtom } from '@/jotai/printer.ts';
import { confirmAction } from '@/components/ui/confirm.ts';
import { Panel } from '@/components/ui/settings.tsx';

const jobsUrl = '/api/vm/usb/printer/jobs';
type Queue = { jobs: { name: string; size: number }[] };

export const PrinterJobs = ({ enabled }: { enabled: boolean }) => {
  const { t } = useTranslation();
  const [queue, setQueue] = useState<Queue>();
  const [failed, setFailed] = useState(false);
  const receiver = useAtomValue(printReceiverAtom);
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

  if (!enabled && !queue?.jobs.length && !failed) return null;
  return (
    <Panel>
      {enabled && (
        <div className="space-y-1 text-sm">
          <strong>NanoKVM Printer</strong>
          <p>{t(key + 'setup')}</p>
          <p className="text-fg-muted">{t(key + receiver)}</p>
        </div>
      )}
      {failed && <Alert type="error" message={t(key + 'storage')} />}
      {!!queue?.jobs.length && <strong>{t(key + 'title')}</strong>}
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
