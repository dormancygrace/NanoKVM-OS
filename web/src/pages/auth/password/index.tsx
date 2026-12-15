import { useEffect, useState } from 'react';
import { useAuth } from '@/contexts/auth.ts';
import { Button, Card, Form, Input, message } from 'antd';
import { LockIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';
import { useNavigate } from 'react-router-dom';

import * as api from '@/api/auth.ts';
import { notifyAuthExpired } from '@/lib/auth-events.ts';
import { Head } from '@/components/head.tsx';
import { ThemeToggle } from '@/components/theme-toggle.tsx';
import { UsernameHint } from '@/components/username-hint.tsx';

// This code is specific to POST /api/auth/password. The backend uses it when
// the authenticated user cannot verify their current password.
const invalidCurrentPasswordCode = -3;
// POST /api/auth/password: the new password was rejected; msg says why.
const invalidNewPasswordCode = -5;

export const Password = () => {
  const { t } = useTranslation();
  const [msg, setMsg] = useState('');
  const navigate = useNavigate();
  const { account } = useAuth();
  const forced = account.mustChangePassword === true;

  useEffect(() => {
    if (msg) {
      setTimeout(() => setMsg(''), 3000);
    }
  }, [msg]);

  function changePassword(values: any) {
    if (values.password !== values.password2) {
      setMsg(t('auth.differentPassword'));
      return;
    }
    const currentPassword = forced ? '' : values.currentPassword;
    const password = values.password;

    api
      .changePassword(currentPassword, password)
      .then((rsp) => {
        if (rsp.code !== 0) {
          setMsg(
            rsp.code === invalidCurrentPasswordCode
              ? t('auth.invalidCurrentPassword')
              : rsp.code === invalidNewPasswordCode && rsp.msg
                ? rsp.msg
                : t('auth.error')
          );
          return;
        }

        // A forced change signs this browser in with the new password; the
        // reload reads the account again. Otherwise the server ended every
        // session of this user: sign in again.
        if (rsp.data?.signedIn) {
          window.location.replace('/');
          return;
        }
        void message.success(t('auth.passwordChanged'));
        notifyAuthExpired();
        navigate('/auth/login', { replace: true });
      })
      .catch(() => {
        setMsg(t('auth.error'));
      });
  }

  function cancel() {
    // The device stays locked to this page until the factory password changes,
    // so cancelling a forced change logs out (the button says so).
    if (forced) {
      void api
        .logout()
        .catch(() => {
          /* The session is dropped locally either way. */
        })
        .finally(() => {
          notifyAuthExpired();
          navigate('/auth/login', { replace: true });
        });
      return;
    }
    // Return to the previous page without reloading the application.
    if ((window.history.state?.idx ?? 0) > 0) navigate(-1);
    else navigate('/', { replace: true });
  }

  return (
    <>
      <Head title={t('head.changePassword')} />

      {/* As on the pages behind the sign-in: the theme is this browser's. */}
      <div className="fixed right-4 bottom-4 z-10">
        <ThemeToggle />
      </div>
      <div className="flex min-h-screen flex-col items-center justify-center space-y-5 px-4">
        <h2 className="text-fg text-xl font-semibold">{t('auth.changePassword')}</h2>
        {forced && (
          <p className="text-fg max-w-[450px] text-center">{t('auth.changePasswordDesc')}</p>
        )}

        <Form style={{ minWidth: 'min(300px, 100%)', maxWidth: 500 }} onFinish={changePassword}>
          <UsernameHint username={account.username} />
          {/* The factory password is known; a forced change does not ask for it. */}
          {!forced && (
            <Form.Item
              name="currentPassword"
              rules={[{ required: true, message: t('auth.noEmptyPassword') }]}
            >
              <Input
                size="large"
                prefix={<LockIcon size={14} />}
                type="password"
                autoComplete="current-password"
                placeholder={t('auth.placeholderCurrentPassword')}
              />
            </Form.Item>
          )}

          <Form.Item
            name="password"
            rules={[
              { required: true, message: t('auth.noEmptyPassword') },
              { min: 8, max: 72, message: t('auth.passwordLength') }
            ]}
          >
            <Input
              size="large"
              prefix={<LockIcon size={14} />}
              type="password"
              autoComplete="new-password"
              placeholder={t('auth.placeholderPassword')}
            />
          </Form.Item>

          <Form.Item
            name="password2"
            rules={[
              { required: true, message: t('auth.noEmptyPassword') },
              { min: 8, max: 72, message: t('auth.passwordLength') }
            ]}
          >
            <Input
              size="large"
              prefix={<LockIcon size={14} />}
              type="password"
              autoComplete="new-password"
              placeholder={t('auth.placeholderPassword2')}
            />
          </Form.Item>

          <span className="text-danger">{msg}</span>
          <Form.Item>
            <div className="flex w-full space-x-2">
              <Button type="primary" htmlType="submit" className="w-1/2">
                {t('auth.ok')}
              </Button>
              <Button className="w-1/2" onClick={cancel}>
                {forced ? t('auth.cancelAndLogout') : t('auth.cancel')}
              </Button>
            </div>
          </Form.Item>
        </Form>

        {account.role === 'admin' && (
          <Card className="w-full max-w-[500px]">
            <div>
              <div>{t('auth.tips.change1')}</div>
              <ul className="list-outside list-decimal">
                <li>{t('auth.tips.change2')}</li>
                <li>{t('auth.tips.change3')}</li>
              </ul>
              <div className="text-danger">{t('auth.tips.change4')}</div>
            </div>
          </Card>
        )}
      </div>
    </>
  );
};
