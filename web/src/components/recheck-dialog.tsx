import { useEffect, useEffectEvent, useRef, useState } from 'react';
import { Alert, Input, Modal } from 'antd';
import { useTranslation } from 'react-i18next';

import { getRecheck, recheck, TOTP_CLOCK_NOT_SET } from '@/api/auth.ts';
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
 */
export const RecheckDialog = () => {
  const { t } = useTranslation();
  const [open, setOpen] = useState(false);
  const [totp, setTotp] = useState(false);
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
      setOpen(true);
      void getRecheck()
        .then((rsp) => {
          if (rsp.code === 0) setTotp(rsp.data.totp);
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
      title={t('recheck.title')}
      okText={t('recheck.confirm')}
      cancelText={t('auth.cancel')}
      okButtonProps={{ disabled: !password || (totp && !otp), loading: busy }}
      onOk={() => void submit()}
      onCancel={() => finish(false)}
      destroyOnHidden
    >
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
    </Modal>
  );
};
