import { useCallback, useEffect, useRef, useState } from 'react';
import { Alert, Button } from 'antd';
import { useTranslation } from 'react-i18next';

import * as files from '@/api/files.ts';
import { readWhileVisible } from '@/lib/visible-poll.ts';
import { confirmAction } from '@/components/ui/confirm.ts';

import { CardCopies } from './card-copies.tsx';
import { CardImage } from './card-image.tsx';
import { formatBytes, useFileError } from './file-text.ts';

// The memory card of a NanoKVM Pro: what is in the slot, taking it out and
// formatting it. onChange: whether its files can be read, and which card it is,
// after each change.
export const MemoryCardPanel = ({
  disabled,
  onChange
}: {
  disabled: boolean;
  onChange: (readable: boolean, sequence?: string) => void;
}) => {
  const { t } = useTranslation();
  const errorText = useFileError('settings.files.');
  const [card, setCard] = useState<files.MemoryCard>();
  const [action, setAction] = useState('');
  const [writing, setWriting] = useState(false);
  const [error, setError] = useState('');
  const shown = useRef('');
  const text = (key: string, options = {}) => t('settings.files.card.' + key, options);

  const read = useCallback(async () => {
    try {
      const rsp = await files.getMemoryCard();
      if (rsp.code !== 0) return;
      setCard(rsp.data);
      const readable = rsp.data.state === 'mounted' || rsp.data.state === 'ready';
      const now = `${rsp.data.sequence} ${readable}`;
      if (shown.current === now) return;
      shown.current = now;
      onChange(readable, rsp.data.sequence);
    } catch {
      // The next read tells.
    }
    // The parent's setter does not change.
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, []);
  useEffect(() => readWhileVisible(read, 3000), [read]);

  async function run(name: string, request: () => Promise<{ code: number; msg: string }>) {
    setAction(name);
    setError('');
    let reason = '';
    try {
      const rsp = await request();
      reason = rsp.code === 0 ? '' : rsp.msg;
      if (reason) setError(reason);
      else if (name === 'format') shown.current = '';
    } catch {
      setError('io');
    }
    await read();
    setAction('');
    return reason;
  }

  async function share() {
    const ok = await confirmAction({
      title: text('shareTitle'),
      content: text('shareConfirm'),
      okText: text('share')
    });
    if (ok) await run('share', () => files.shareMemoryCard(sequence));
  }

  async function unshare() {
    if ((await run('unshare', () => files.unshareMemoryCard())) !== 'locked') return;
    const ok = await confirmAction({
      title: t('image.forceEject'),
      content: text('lockedConfirm'),
      okText: t('image.forceEject'),
      danger: true,
      safeDefault: true
    });
    if (ok) await run('unshare', () => files.unshareMemoryCard(true));
  }

  if (!card) return null;
  const { state, sequence = '', size = 0, model = '' } = card;
  const details = { size: formatBytes(size), model };
  const readable = state === 'mounted' || state === 'ready';
  const locked = disabled || !!action || writing;

  async function format() {
    const ok = await confirmAction({
      title: text('formatTitle'),
      content: text(state === 'system' ? 'formatSystem' : 'formatConfirm', details),
      okText: text('format'),
      danger: true,
      safeDefault: true
    });
    if (ok) await run('format', () => files.formatMemoryCard(sequence));
  }

  return (
    <section className="text-fg flex flex-col gap-3">
      <div hidden={state === 'busy'}>
        {state === 'none' ? text('none') : text('name', details)}
        {card.fileSystem && (
          <span className="text-fg-muted">
            {' · ' + (card.fileSystem === 'exfat' ? 'exFAT' : 'FAT')}
          </span>
        )}
      </div>
      {!readable && state !== 'none' && (
        <Alert
          type="info"
          showIcon
          title={text('states.' + state, { drive: (card.drive ?? 0) + 1 })}
        />
      )}
      {card.readOnly && <p className="text-fg-muted m-0 text-xs">{text('readOnly')}</p>}
      {state !== 'none' && state !== 'busy' && (
        <div className="flex flex-wrap gap-2">
          {readable && (
            <Button
              disabled={locked}
              loading={action === 'eject'}
              onClick={() => void run('eject', files.ejectMemoryCard)}
            >
              {text('eject')}
            </Button>
          )}
          {state === 'ejected' && (
            <Button
              disabled={locked}
              loading={action === 'mount'}
              onClick={() => void run('mount', files.mountMemoryCard)}
            >
              {text('mount')}
            </Button>
          )}
          {(state === 'shared' || state === 'returning') && (
            <Button disabled={locked} loading={action === 'unshare'} onClick={() => void unshare()}>
              {text('unshare')}
            </Button>
          )}
          {state !== 'shared' && state !== 'returning' && (
            <Button disabled={locked} loading={action === 'share'} onClick={() => void share()}>
              {text('share')}
            </Button>
          )}
          {state !== 'shared' && (
            <Button
              danger
              disabled={locked || card.readOnly}
              loading={action === 'format'}
              onClick={() => void format()}
            >
              {text('format')}
            </Button>
          )}
        </div>
      )}
      <CardImage card={card} disabled={disabled || !!action} onBusy={setWriting} />
      {error && <Alert type="error" showIcon title={errorText(error)} />}
      <CardCopies ready={readable} sequence={sequence} />
    </section>
  );
};
