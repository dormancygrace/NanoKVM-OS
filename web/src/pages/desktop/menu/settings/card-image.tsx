import { useCallback, useEffect, useState } from 'react';
import { Alert, Button, Modal, Progress, Radio, Spin } from 'antd';
import { useTranslation } from 'react-i18next';

import * as files from '@/api/files.ts';
import { readWhileVisible } from '@/lib/visible-poll.ts';
import { useOrder } from '@/hooks/useOrder.ts';
import { useUntilRead } from '@/hooks/useUntilRead.ts';

import { formatBytes, useFileError } from './file-text.ts';

const release = '.';

// Writing a disk image to the memory card: an image in /data or NanoKVM OS.
// It goes on without this page, which finds it again when it is opened.
// onBusy: whether one is on its way, for the other controls of the card.
export const CardImage = ({
  card,
  disabled,
  onBusy
}: {
  card: files.MemoryCard;
  disabled: boolean;
  onBusy: (busy: boolean) => void;
}) => {
  const { t } = useTranslation();
  const errorText = useFileError('settings.files.');
  const [job, setJob] = useState<files.CardImageJob>();
  // The job that was started or seen running here: its result is news.
  const [seen, setSeen] = useState(0);
  const [images, setImages] = useState<{ path: string; size: number }[]>();
  // The card the dialog was opened for.
  const [target, setTarget] = useState<files.MemoryCard>();
  const [choice, setChoice] = useState(release);
  const [starting, setStarting] = useState(false);
  const [error, setError] = useState('');
  const text = (key: string, options = {}) => t('settings.files.card.' + key, options);

  const order = useOrder();
  const read = useCallback(async () => {
    const question = order.ask();
    try {
      const rsp = await files.getCardImageJob();
      if (rsp.code !== 0 || !order.take(question)) return undefined;
      setJob(rsp.data);
      if (rsp.data.running) setSeen(rsp.data.id);
      return rsp.data;
    } catch {
      // The next read tells.
      return undefined;
    }
  }, [order]);
  const { pending, follow } = useUntilRead(read);
  const running = !!job?.running;
  const busy = running || pending;
  useEffect(() => onBusy(busy), [busy, onBusy]);
  useEffect(() => {
    void read();
  }, [read]);
  useEffect(
    () => (running ? readWhileVisible(async () => void (await read()), 1000) : undefined),
    [running, read]
  );

  function open() {
    setTarget(card);
    setChoice(release);
    setImages(undefined);
    setError('');
    files
      .getCardImages()
      .then((rsp) => setImages(rsp.code === 0 ? rsp.data.images : []))
      .catch(() => setImages([]));
  }

  async function start() {
    setStarting(true);
    try {
      const rsp = await files.writeCardImage(
        target?.sequence ?? '',
        choice === release ? undefined : choice
      );
      // One that has ended by the first answer is this one too.
      if (rsp.code !== 0) setError(rsp.msg);
      else {
        order.forget();
        follow(() => setSeen(rsp.data.id));
      }
    } catch {
      // The answer may be lost and the job run all the same.
      order.forget();
      follow((now) => (job && now.id !== job.id ? setSeen(now.id) : setError('io')));
    }
    setStarting(false);
    setTarget(undefined);
  }

  if (pending || !job) {
    if (!pending) return null;
    return (
      <div className="flex items-center gap-3">
        <Spin size="small" />
        {text('starting')}
      </div>
    );
  }
  if (job.running) {
    const rate = job.elapsed > 1000 ? (job.bytes * 8) / job.elapsed / 1000 : 0;
    return (
      <div className="flex flex-col gap-2">
        <div>{text(job.phase || 'write')}</div>
        <div className="text-sm break-all">{job.name}</div>
        <Progress
          percent={job.total ? Math.floor((job.bytes * 100) / job.total) : 0}
          status="active"
        />
        <div className="text-fg-muted text-xs">
          {formatBytes(job.bytes)} / {formatBytes(job.total)}
          {rate > 0 &&
            ' · ' + t('settings.files.job.rate', { value: rate.toFixed(rate < 10 ? 1 : 0) })}
        </div>
        <div>
          <Button onClick={() => void files.cancelCardImage().catch(() => undefined)}>
            {t('settings.usb.userDisk.files.cancel')}
          </Button>
        </div>
      </div>
    );
  }

  const possible = !['none', 'shared', 'busy'].includes(card.state) && !card.readOnly;
  return (
    <>
      {possible && (
        <div>
          <Button disabled={disabled} onClick={open}>
            {text('writeImage')}
          </Button>
        </div>
      )}
      {error && <Alert type="error" showIcon title={errorText(error)} />}
      {!error && job.id > 0 && seen === job.id && (
        <Alert
          type={job.reason ? 'error' : 'success'}
          showIcon
          closable
          onClose={() => setSeen(0)}
          title={job.reason ? errorText(job.reason) : text('written', { name: job.name })}
        />
      )}
      <Modal
        open={!!target}
        title={text('writeImage')}
        okText={text('erase')}
        okButtonProps={{ danger: true }}
        confirmLoading={starting}
        onOk={() => void start()}
        onCancel={() => setTarget(undefined)}
      >
        <div className="flex flex-col gap-4">
          <Alert
            type="warning"
            showIcon
            title={text('writeHint', {
              model: target?.model,
              size: formatBytes(target?.size ?? 0)
            })}
          />
          <Radio.Group
            className="flex flex-col gap-3"
            value={choice}
            onChange={(event) => setChoice(event.target.value)}
          >
            <Radio value={release}>
              {text('release')}
              <div className="text-fg-muted text-xs">{text('releaseHint')}</div>
            </Radio>
            {images && (
              <div className="text-fg-muted text-xs">
                {text('fromData')}
                {!images.length && '. ' + text('noImages')}
              </div>
            )}
            {images?.map(({ path, size }) => (
              <Radio key={path} value={path}>
                <span className="break-all">{path}</span>
                <span className="text-fg-muted text-xs">{' · ' + formatBytes(size)}</span>
              </Radio>
            ))}
          </Radio.Group>
        </div>
      </Modal>
    </>
  );
};
