import { useState } from 'react';
import { Alert, Button, Progress } from 'antd';
import { useTranslation } from 'react-i18next';

import * as files from '@/api/files.ts';
import type { useFileJob } from '@/hooks/useFileJob.ts';

import { formatBytes, useFileError } from './file-text.ts';

// What a file job does, how fast, and how the last one ended.
export const FileJobPanel = ({ job: state }: { job: ReturnType<typeof useFileJob> }) => {
  const { t } = useTranslation();
  const errorText = useFileError('settings.files.');
  const [closed, setClosed] = useState(0);
  const { job, pending, error, finished } = state;
  const failed = error && <Alert type="error" showIcon title={errorText(error)} />;
  const text = (key: string, options = {}) => t('settings.files.job.' + key, options);
  const cancel = (
    <div>
      <Button onClick={() => void files.cancelFileJob().catch(() => undefined)}>
        {t('settings.usb.userDisk.files.cancel')}
      </Button>
    </div>
  );
  if (pending) {
    return (
      <div className="text-fg flex flex-col gap-2">
        <Progress percent={100} showInfo={false} status="active" />
        {cancel}
      </div>
    );
  }
  if (!job || job.state === 'none') return failed;

  if (job.state === 'running') {
    const rate = job.elapsed > 1000 ? (job.bytes * 8) / job.elapsed / 1000 : 0;
    return (
      <div className="text-fg flex flex-col gap-2">
        <div>{text(job.operation)}</div>
        <div className="text-sm break-all">{job.current}</div>
        <Progress
          percent={Math.floor(
            job.total
              ? (Math.min(job.bytes, job.total) * 100) / job.total
              : ((job.finished + job.failed) * 100) / job.items
          )}
          status="active"
        />
        {job.total > 0 && (
          <div className="text-fg-muted text-xs">
            {formatBytes(job.bytes)} / {formatBytes(job.total)}
            {rate > 0 && ' · ' + text('rate', { value: rate.toFixed(rate < 10 ? 1 : 0) })}
          </div>
        )}
        {cancel}
        {failed}
      </div>
    );
  }
  // An earlier result is no news to somebody who opens the page, unless
  // something went wrong.
  if (closed === job.id || (!finished && !job.failed)) return failed;
  return (
    <>
      <Alert
        type={job.failed ? 'warning' : 'info'}
        showIcon
        closable
        onClose={() => setClosed(job.id)}
        title={text(job.state === 'canceled' ? 'canceled' : 'done', {
          done: job.finished,
          total: job.items
        })}
        description={
          job.problems.length > 0 && (
            <ul className="m-0 list-none p-0 break-words">
              {job.problems.map(({ path, reason }) => (
                <li key={path}>
                  {path}: {errorText(reason)}
                </li>
              ))}
              {job.failed > job.problems.length && <li>…</li>}
            </ul>
          )
        }
      />
      {failed}
    </>
  );
};
