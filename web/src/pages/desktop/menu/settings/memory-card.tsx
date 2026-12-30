import { useCallback, useEffect, useRef, useState } from 'react';
import { Alert, Button } from 'antd';
import { useTranslation } from 'react-i18next';

import * as files from '@/api/files.ts';
import { readWhileVisible } from '@/lib/visible-poll.ts';
import { confirmAction } from '@/components/ui/confirm.ts';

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
    try {
      const rsp = await request();
      if (rsp.code !== 0) setError(rsp.msg);
      else if (name === 'format') shown.current = '';
    } catch {
      setError('io');
    }
    await read();
    setAction('');
  }

  if (!card) return null;
  const { state, sequence = '', size = 0, model = '' } = card;
  const details = { size: formatBytes(size), model };
  const readable = state === 'mounted' || state === 'ready';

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
      <div>
        {state === 'none' ? text('none') : text('name', details)}
        {card.fileSystem && (
          <span className="text-fg-muted">
            {' · ' + (card.fileSystem === 'exfat' ? 'exFAT' : 'FAT')}
          </span>
        )}
      </div>
      {!readable && state !== 'none' && (
        <Alert type="info" showIcon title={text('states.' + state)} />
      )}
      {card.readOnly && <p className="text-fg-muted m-0 text-xs">{text('readOnly')}</p>}
      {state !== 'none' && (
        <div className="flex flex-wrap gap-2">
          {readable && (
            <Button
              disabled={disabled || !!action}
              loading={action === 'eject'}
              onClick={() => void run('eject', files.ejectMemoryCard)}
            >
              {text('eject')}
            </Button>
          )}
          {state === 'ejected' && (
            <Button
              disabled={disabled || !!action}
              loading={action === 'mount'}
              onClick={() => void run('mount', files.mountMemoryCard)}
            >
              {text('mount')}
            </Button>
          )}
          <Button
            danger
            disabled={disabled || !!action || card.readOnly}
            loading={action === 'format'}
            onClick={() => void format()}
          >
            {text('format')}
          </Button>
        </div>
      )}
      {error && <Alert type="error" showIcon title={errorText(error)} />}
    </section>
  );
};
