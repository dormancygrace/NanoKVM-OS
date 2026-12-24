import { useEffect, useEffectEvent, useRef, useState } from 'react';
import { Alert, Button, Input, Modal } from 'antd';
import { useTranslation } from 'react-i18next';

import {
  getRecheck,
  LOGIN_DIRECTORY_DOWN,
  LOGIN_NO_ACCESS,
  recheck,
  TOTP_CLOCK_NOT_SET
} from '@/api/auth.ts';
import { oidcStartPath } from '@/api/external-sign-in.ts';
import {
  RECHECK_ABANDONED_EVENT,
  RECHECK_EVENT,
  type RecheckRequest,
  type RecheckTarget
} from '@/lib/recheck.ts';

/*
 * The password (and second-factor) confirmation that actions acting as root
 * ask for: a shell, scripts, scheduled commands, accounts, SSH and the TLS
 * certificate. Opened by requestRecheck(); mounted once for the whole app.
 * An account of an OpenID Connect provider has no password here: its person
 * signs in there once more, in a window of its own.
 */
export const RecheckDialog = () => {
  const { t } = useTranslation();
  const [open, setOpen] = useState(false);
  const [totp, setTotp] = useState(false);
  const [oidc, setOidc] = useState(false);
  const [asked, setAsked] = useState(false);
  const [password, setPassword] = useState('');
  const [otp, setOtp] = useState('');
  const [error, setError] = useState('');
  const [busy, setBusy] = useState(false);
  const [target, setTarget] = useState<RecheckTarget>('device');
  const waiting = useRef<((confirmed: boolean) => void)[]>([]);

  const finish = (confirmed: boolean) => {
    const resolves = waiting.current;
    waiting.current = [];
    setOpen(false);
    setPassword('');
    setOtp('');
    resolves.forEach((resolve) => resolve(confirmed));
  };
  const abandoned = useEffectEvent(() => finish(false));

  useEffect(() => {
    const onRequest = (event: Event) => {
      const { resolve, target } = (event as CustomEvent<RecheckRequest>).detail;
      waiting.current.push(resolve);
      setTarget(target);
      setPassword('');
      setOtp('');
      setError('');
      setAsked(false);
      setOpen(true);
      void getRecheck()
        .then((rsp) => {
          if (rsp.code !== 0) return;
          setTotp(rsp.data.totp);
          setOidc(rsp.data.oidc === true);
        })
        .catch(() => undefined);
    };
    const onAbandoned = () => abandoned();
    window.addEventListener(RECHECK_EVENT, onRequest);
    window.addEventListener(RECHECK_ABANDONED_EVENT, onAbandoned);
    return () => {
      window.removeEventListener(RECHECK_EVENT, onRequest);
      window.removeEventListener(RECHECK_ABANDONED_EVENT, onAbandoned);
    };
  }, []);

  // The window at the provider says nothing to this page: the server knows.
  useEffect(() => {
    if (!open || !asked) return;
    const timer = window.setInterval(() => {
      void getRecheck()
        .then((rsp) => {
          if (rsp.code === 0 && rsp.data.fresh) finish(true);
        })
        .catch(() => undefined);
    }, 1500);
    return () => window.clearInterval(timer);
  }, [open, asked]);

  const askProvider = () => {
    window.open(`${oidcStartPath}?confirm=1`, 'nanokvm-confirm', 'popup,width=520,height=720');
    setAsked(true);
  };

  const submit = async () => {
    if (!password || (totp && !otp) || busy) return;
    setBusy(true);
    setError('');
    try {
      const rsp = await recheck(password, otp);
      if (rsp.code === 0) {
        finish(true);
      } else if (rsp.code === -3) {
        setError(t('auth.invalidCurrentPassword'));
      } else if (rsp.code === -2) {
        setError(t('auth.totp.invalidCode'));
      } else if (rsp.code === TOTP_CLOCK_NOT_SET) {
        setError(t('auth.totp.clockNotSet'));
      } else if (rsp.code === LOGIN_DIRECTORY_DOWN) {
        setError(t('auth.external.directoryDown'));
      } else if (rsp.code === LOGIN_NO_ACCESS) {
        setError(t('auth.external.role'));
      } else {
        setError(rsp.msg || t('recheck.failed'));
      }
    } catch {
      setError(t('recheck.failed'));
    } finally {
      setBusy(false);
    }
  };

  return (
    <Modal
      open={open}
      // Above every page dialog: a request from a dialog nested in Settings
      // (z-index 1000 plus 100 a level) waits for this one. Below antd's
      // message (2010), so a toast meanwhile stays readable.
      zIndex={1900}
      title={t(oidc ? 'recheck.providerTitle' : 'recheck.title')}
      okText={t('recheck.confirm')}
      cancelText={t('auth.cancel')}
      okButtonProps={{ disabled: !password || (totp && !otp), loading: busy }}
      onOk={() => void submit()}
      onCancel={() => finish(false)}
      footer={oidc ? null : undefined}
      destroyOnHidden
    >
      {oidc ? (
        <div className="flex flex-col gap-3">
          <p className="text-fg-muted m-0 text-sm">
            {t(target === 'computer' ? 'recheck.providerComputer' : 'recheck.providerDescription')}
          </p>
          <Button type="primary" onClick={askProvider}>
            {t('recheck.provider')}
          </Button>
          {asked && <p className="text-fg-muted m-0 text-sm">{t('recheck.providerWaiting')}</p>}
        </div>
      ) : (
        <div className="flex flex-col gap-3">
          <p className="text-fg-muted m-0 text-sm">
            {t(target === 'computer' ? 'recheck.computer' : 'recheck.description')}
          </p>
          <Input.Password
            autoFocus
            autoComplete="current-password"
            placeholder={t('recheck.password')}
            aria-label={t('recheck.password')}
            value={password}
            onChange={(e) => setPassword(e.target.value)}
            onPressEnter={() => void submit()}
          />
          {totp && (
            <Input
              inputMode="numeric"
              autoComplete="one-time-code"
              placeholder={t('recheck.code')}
              aria-label={t('recheck.code')}
              value={otp}
              onChange={(e) => setOtp(e.target.value.trim())}
              onPressEnter={() => void submit()}
            />
          )}
          {error && <Alert type="error" showIcon title={error} />}
        </div>
      )}
    </Modal>
  );
};
