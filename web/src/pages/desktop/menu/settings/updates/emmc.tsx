import { useCallback, useEffect, useState } from 'react';
import { Alert, Button, Checkbox, Modal, Spin } from 'antd';
import { useTranslation } from 'react-i18next';

import * as api from '@/api/emmc.ts';
import { showRequestError } from '@/lib/show-request-error.ts';
import { readWhileVisible } from '@/lib/visible-poll.ts';
import { useOrder } from '@/hooks/useOrder.ts';
import { useUntilRead } from '@/hooks/useUntilRead.ts';
import { confirmAction } from '@/components/ui/confirm.ts';

import { formatBytes } from '../file-text.ts';

const reasons = [
  'source',
  'target',
  'data',
  'inUse',
  'busy',
  'space',
  'write',
  'verify',
  'interrupted',
  'noSystem',
  'mode',
  'reboot'
];

// A NanoKVM Pro that runs from an SD card: this system on its eMMC. Nothing
// is shown elsewhere. onBusy: whether an installation is on its way.
export const EmmcInstall = ({
  disabled,
  onBusy
}: {
  disabled: boolean;
  onBusy: (busy: boolean) => void;
}) => {
  const { t } = useTranslation();
  const [emmc, setEmmc] = useState<api.Emmc>();
  const [open, setOpen] = useState(false);
  const [wipe, setWipe] = useState(false);
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState('');
  const [restarting, setRestarting] = useState(false);
  const text = (key: string, options = {}) => t('settings.updates.emmc.' + key, options);
  const errorText = (reason: string) =>
    text('errors.' + (reasons.includes(reason) ? reason : 'write'));

  const order = useOrder();
  const read = useCallback(async () => {
    const question = order.ask();
    try {
      const rsp = await api.getEmmc();
      if (rsp.code !== 0 || !order.take(question)) return undefined;
      setEmmc(rsp.data);
      return rsp.data;
    } catch {
      // The next read tells.
      return undefined;
    }
  }, [order]);
  const { pending, follow } = useUntilRead(read);
  const running = !!emmc?.running || pending;
  useEffect(() => onBusy(running), [running, onBusy]);
  useEffect(() => {
    void read();
  }, [read]);
  useEffect(
    () =>
      running && !pending ? readWhileVisible(async () => void (await read()), 2000) : undefined,
    [running, pending, read]
  );

  async function run(request: () => Promise<{ code: number; msg: string }>) {
    setBusy(true);
    setError('');
    let done = false,
      lost = false;
    try {
      const rsp = await request();
      done = rsp.code === 0;
      if (!done) setError(rsp.msg);
    } catch (e) {
      lost = true;
      showRequestError(e, 'settings.updates.requestFailed');
    }
    setBusy(false);
    return { done, lost };
  }
  async function install() {
    const { done, lost } = await run(() => api.installOnEmmc(wipe));
    setOpen(false);
    order.forget();
    // Without an answer it may run all the same.
    if (done || lost) follow(() => undefined);
    else await read();
  }
  async function start() {
    const ok = await confirmAction({
      title: text('start'),
      content: text('startConfirm'),
      okText: text('start')
    });
    if (ok && (await run(api.startFromEmmc)).done) setRestarting(true);
  }

  if (!emmc?.available) return null;
  const { phase, reason, system } = emmc;
  if (restarting) return <Alert type="info" showIcon title={text('restarting')} />;
  return (
    <section className="flex flex-col gap-3">
      <div className="text-fg font-medium">{text('title')}</div>
      {running ? (
        <>
          <div className="flex items-center gap-3">
            <Spin size="small" />
            {text('phases.' + (emmc.running && phase ? phase : 'check'))}
          </div>
          <Alert type="warning" showIcon title={text('power')} />
        </>
      ) : (
        <>
          <p className="text-fg-muted m-0 text-sm">
            {text('running')}{' '}
            {system &&
              phase !== 'done' &&
              text('holds.' + system, { size: formatBytes(emmc.size ?? 0) })}
          </p>
          {phase === 'done' && <Alert type="success" showIcon title={text('done')} />}
          {phase === 'failed' && (
            <Alert
              type="error"
              showIcon
              title={text('failed')}
              description={errorText(reason ?? '')}
            />
          )}
          {error && <Alert type="error" showIcon title={errorText(error)} />}
          <div className="flex flex-wrap gap-2">
            {system && system !== 'none' && (
              <Button
                type={phase === 'done' ? 'primary' : 'default'}
                disabled={disabled || busy}
                onClick={() => void start()}
              >
                {text('start')}
              </Button>
            )}
            <Button
              danger
              disabled={disabled || busy}
              onClick={() => {
                setWipe(false);
                setOpen(true);
              }}
            >
              {text('install')}
            </Button>
          </div>
        </>
      )}
      <Modal
        open={open}
        title={text('install')}
        okText={text('confirm')}
        okButtonProps={{ danger: true }}
        confirmLoading={busy}
        onOk={() => void install()}
        onCancel={() => setOpen(false)}
      >
        <div className="flex flex-col gap-4">
          <Alert
            type="warning"
            showIcon
            title={text('warning')}
            description={system === 'stock' ? text('stockWarning') : undefined}
          />
          {system !== 'stock' && emmc.data && (
            <Checkbox checked={wipe} onChange={(event) => setWipe(event.target.checked)}>
              {text('wipe')}
            </Checkbox>
          )}
          <p className="m-0 text-sm">{text('power')}</p>
        </div>
      </Modal>
    </section>
  );
};
