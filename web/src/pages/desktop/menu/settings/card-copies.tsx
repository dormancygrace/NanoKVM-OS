import { useEffect, useRef, useState } from 'react';
import { Alert, Button, Input, Select, Switch } from 'antd';
import { useTranslation } from 'react-i18next';

import * as files from '@/api/files.ts';
import { showRequestError } from '@/lib/show-request-error.ts';
import { readWhileVisible } from '@/lib/visible-poll.ts';
import { SettingRow } from '@/components/ui/settings.tsx';

import { useFileError } from './file-text.ts';
import { Fold } from './updates/components.tsx';

// What the NanoKVM copies to its memory card by itself. ready: the card's
// files can be read now. sequence: which card it is.
export const CardCopies = ({ ready, sequence }: { ready: boolean; sequence: string }) => {
  const { t, i18n } = useTranslation();
  const errorText = useFileError('settings.files.');
  const [status, setStatus] = useState<files.CardCopiesStatus>();
  const [password, setPassword] = useState('');
  const [busy, setBusy] = useState('');
  const [error, setError] = useState('');
  // Counts the requests that change it: an older answer comes too late then.
  const turn = useRef(0);
  const text = (key: string, options = {}) => t('settings.files.card.copies.' + key, options);

  // Copies are made without this page, and another card has its own.
  useEffect(() => {
    let active = true;
    const stop = readWhileVisible(async () => {
      const asked = turn.current;
      try {
        const rsp = await files.getCardCopies();
        if (active && rsp.code === 0 && asked === turn.current) setStatus(rsp.data);
      } catch {
        // The next read tells.
      }
    }, 10000);
    return () => {
      active = false;
      stop();
    };
  }, [ready, sequence]);

  async function run(name: string, request: () => ReturnType<typeof files.getCardCopies>) {
    turn.current++;
    setBusy(name);
    setError('');
    let done = false;
    try {
      const rsp = await request();
      done = rsp.code === 0;
      if (done) setStatus(rsp.data);
      else setError(rsp.msg);
    } catch (e) {
      showRequestError(e);
    }
    turn.current++;
    setBusy('');
    return done;
  }

  if (!status) return null;
  const { settings, every, recordings, logs, at, checked, reason } = status;
  const time = (seconds: number) => ({
    time: new Date(seconds * 1000).toLocaleString(i18n.language)
  });
  // The typed password goes with its own button and with the switch above it.
  async function save(change: Partial<files.CardCopies>, withPassword = !!change.settings) {
    const next = { settings, every, recordings, logs, ...change };
    // Before the server asks for the account's password.
    if (next.settings && !status?.password && password.length < 6) return setError('password');
    const request = { ...next, password: withPassword ? password : '' };
    if ((await run('save', () => files.setCardCopies(request))) && withPassword) setPassword('');
  }
  const row = (key: 'settings' | 'recordings' | 'logs', on: boolean) => (
    <SettingRow label={text(key)} description={text(key + 'Hint')} htmlFor={'card-copies-' + key}>
      <Switch
        id={'card-copies-' + key}
        aria-describedby={`card-copies-${key}-description`}
        checked={on}
        disabled={!!busy}
        onChange={(value) => void save({ [key]: value })}
      />
    </SettingRow>
  );

  return (
    <Fold title={text('title')}>
      <p className="text-fg-muted m-0 text-xs">{text('hint')}</p>
      {row('settings', settings)}
      <SettingRow
        label={text('password')}
        description={text(status.password ? 'passwordKept' : 'passwordHint')}
        htmlFor="card-copies-password"
      >
        <div className="flex gap-2">
          <Input.Password
            id="card-copies-password"
            aria-describedby="card-copies-password-description"
            autoComplete="new-password"
            maxLength={256}
            value={password}
            disabled={!!busy}
            onChange={(event) => setPassword(event.target.value)}
          />
          {status.password && password && (
            <Button disabled={!!busy || password.length < 6} onClick={() => void save({}, true)}>
              {text('save')}
            </Button>
          )}
        </div>
      </SettingRow>
      {settings && (
        <SettingRow label={text('every')}>
          <Select
            aria-label={text('every')}
            className="min-w-36"
            value={every}
            disabled={!!busy}
            onChange={(value) => void save({ every: value })}
            options={(['day', 'week'] as const).map((value) => ({ value, label: text(value) }))}
          />
        </SettingRow>
      )}
      {row('recordings', recordings)}
      {row('logs', logs)}
      {(settings || recordings || logs) && (
        <div className="flex flex-col items-start gap-2">
          <Button
            disabled={!ready || !!busy}
            loading={busy === 'run'}
            onClick={() => void run('run', files.runCardCopies)}
          >
            {text('now')}
          </Button>
          {ready && (at > 0 || (checked > 0 && !reason)) && (
            <span className="text-fg-muted text-xs">
              {[
                at > 0 && text('done', time(at)),
                checked > 0 && !reason && text('checked', time(checked))
              ]
                .filter(Boolean)
                .join(' ')}
            </span>
          )}
        </div>
      )}
      {(error || reason) && <Alert type="error" showIcon title={errorText(error || reason)} />}
    </Fold>
  );
};
