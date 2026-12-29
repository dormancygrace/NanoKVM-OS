import { ReactElement, useCallback, useEffect, useState } from 'react';
import { Button, Divider, Form, Input } from 'antd';
import { useAtomValue } from 'jotai';
import { KeyRoundIcon, LockIcon, UserIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';
import { useNavigate, useSearchParams } from 'react-router-dom';

import * as api from '@/api/auth.ts';
import { getSignInMethods, oidcStartPath } from '@/api/external-sign-in.ts';
import type { ApiResponse } from '@/lib/http.ts';
import { signInProblem } from '@/lib/sign-in-problem.ts';
import { formatRemaining } from '@/lib/update-trial.ts';
import { brandingAtom, brandingLogo } from '@/jotai/branding';
import { themeAtom } from '@/jotai/settings.ts';
import { Head } from '@/components/head.tsx';
import { ThemeToggle } from '@/components/theme-toggle.tsx';

import { Tips } from './tips.tsx';

const secondsTo = (until: number) => Math.ceil((until - Date.now()) / 1000);

// The time left of a lockout after too many wrong passwords, counted down.
const LockedFor = ({ until, onEnd }: { until: number; onEnd: () => void }) => {
  const { t } = useTranslation();
  const [seconds, setSeconds] = useState(() => secondsTo(until));
  const text = t('auth.lockedFor', { time: formatRemaining(seconds) });
  const [announced] = useState(text);

  useEffect(() => {
    const timer = setInterval(() => {
      const left = secondsTo(until);
      if (left > 0) setSeconds(left);
      else onEnd();
    }, 1000);
    return () => clearInterval(timer);
  }, [until, onEnd]);

  return (
    <>
      {/* a screen reader says it once, not every second */}
      <span className="sr-only">{announced}</span>
      <span aria-hidden className="tabular-nums">
        {text}
      </span>
    </>
  );
};

export const Login = (): ReactElement => {
  const branding = useAtomValue(brandingAtom);
  const theme = useAtomValue(themeAtom);
  const navigate = useNavigate();
  const { t } = useTranslation();

  const [isLoading, setIsloading] = useState(false);
  const [msg, setMsg] = useState('');
  // when this address may try again, 0: it is not locked out
  const [lockedUntil, setLockedUntil] = useState(0);
  const unlock = useCallback(() => setLockedUntil(0), []);

  useEffect(() => {
    api
      .getAccount()
      .then((rsp) => {
        if (rsp.code === 0 && rsp.data?.username) {
          navigate('/', { replace: true });
        }
      })
      .catch(() => {});
  }, [navigate]);

  // The OpenID Connect provider: its button, and why a sign-in there failed.
  const [searchParams, setSearchParams] = useSearchParams();
  const problem = searchParams.get('sso');
  const [provider, setProvider] = useState('');
  useEffect(() => {
    getSignInMethods()
      .then((rsp) => {
        if (rsp.code === 0) setProvider(rsp.data?.oidc ?? '');
      })
      .catch(() => {});
  }, []);

  useEffect(() => {
    if (msg) {
      setTimeout(() => setMsg(''), 3000);
    }
  }, [msg]);

  // The login waiting for the second factor.
  // It comes in the address when the password was not needed: the account is
  // linked to a person who has signed in at the provider.
  const [challenge, setChallenge] = useState(() => searchParams.get('challenge') ?? '');
  useEffect(() => {
    if (searchParams.has('challenge')) setSearchParams({}, { replace: true });
  }, [searchParams, setSearchParams]);

  function fail(rsp: ApiResponse, secondFactor: boolean) {
    const wait = rsp.code === -5 ? (rsp.data as { retryAfter?: number } | null)?.retryAfter : 0;
    setLockedUntil(wait ? Date.now() + wait * 1000 : 0);
    setMsg(wait ? '' : failure(rsp.code, secondFactor));
  }

  function failure(code: number, secondFactor: boolean) {
    if (code === -2) return t(secondFactor ? 'auth.totp.invalidCode' : 'auth.invalidUser');
    if (code === -5) return t('auth.locked');
    if (code === -4) return t('auth.globalLocked');
    if (code === api.LOGIN_DIRECTORY_DOWN) return t('auth.external.directoryDown');
    if (code === api.LOGIN_NO_ACCESS) return t('auth.external.role');
    if (code === api.TOTP_CLOCK_NOT_SET) return t('auth.totp.clockNotSet');
    return t('auth.error');
  }

  function login(values: any) {
    if (isLoading) return;
    setIsloading(true);

    const username = values.username;
    const password = values.password;

    api
      .login(username, password)
      .then((rsp) => {
        if (rsp.code === api.LOGIN_TOTP_REQUIRED && rsp.data && 'challenge' in rsp.data) {
          setMsg('');
          setChallenge(rsp.data.challenge);
          return;
        }
        if (rsp.code !== 0) {
          fail(rsp, false);
          return;
        }

        setMsg('');
        navigate('/', { replace: true });
      })
      .catch(() => {
        setMsg(t('auth.error'));
      })
      .finally(() => {
        setIsloading(false);
      });
  }

  function loginTOTP(values: { otp: string }) {
    if (isLoading) return;
    setIsloading(true);
    api
      .loginTOTP(challenge, values.otp)
      .then((rsp) => {
        if (rsp.code === api.LOGIN_EXPIRED) {
          setChallenge('');
          setMsg(t('auth.totp.expired'));
          return;
        }
        if (rsp.code !== 0) {
          fail(rsp, true);
          return;
        }
        setMsg('');
        navigate('/', { replace: true });
      })
      .catch(() => setMsg(t('auth.error')))
      .finally(() => setIsloading(false));
  }

  return (
    <>
      <Head title={t('head.login')} />

      {/* As on the pages behind the sign-in: the theme is this browser's. */}
      <div className="fixed right-4 bottom-4 z-10">
        <ThemeToggle />
      </div>
      <div className="flex h-screen w-screen flex-col items-center justify-center">
        {challenge ? (
          <Form<{ otp: string }>
            key="totp"
            style={{ minWidth: 300, maxWidth: 500 }}
            layout="vertical"
            onFinish={loginTOTP}
          >
            <h2 className="mb-1 text-lg font-medium">{t('auth.totp.title')}</h2>
            <p className="text-fg-muted mb-4 text-sm">{t('auth.totp.prompt')}</p>
            <Form.Item name="otp" rules={[{ required: true, message: t('auth.totp.required') }]}>
              <Input
                size="large"
                autoFocus
                prefix={<KeyRoundIcon size={14} />}
                autoComplete="one-time-code"
                inputMode="text"
                maxLength={16}
                placeholder={t('auth.totp.placeholder')}
              />
            </Form.Item>
            <div className="text-danger pb-1">
              {lockedUntil ? (
                <LockedFor key={lockedUntil} until={lockedUntil} onEnd={unlock} />
              ) : (
                msg
              )}
            </div>
            <Form.Item>
              <Button type="primary" htmlType="submit" className="w-full" loading={isLoading}>
                {t('auth.totp.verify')}
              </Button>
            </Form.Item>
            <Button
              type="link"
              className="px-0"
              onClick={() => {
                setChallenge('');
                setMsg('');
              }}
            >
              {t('auth.totp.back')}
            </Button>
          </Form>
        ) : (
          <Form style={{ minWidth: 300, maxWidth: 500 }} onFinish={login}>
            <div className="flex flex-col items-center justify-center pb-4">
              <img
                id="logo"
                src={brandingLogo(branding, theme)}
                width={300}
                height={branding.customLogoAvailable ? 100 : 180}
                alt={branding.customLogoAvailable ? 'Logo' : 'NanoKVM OS'}
                className="block max-w-full object-contain"
              />
            </div>
            <Form.Item
              name="username"
              rules={[{ required: true, message: t('auth.noEmptyUsername'), min: 1 }]}
            >
              <Input
                size="large"
                prefix={<UserIcon size={14} />}
                placeholder={t('auth.placeholderUsername')}
              />
            </Form.Item>

            <Form.Item
              name="password"
              rules={[{ required: true, message: t('auth.noEmptyPassword'), min: 1 }]}
            >
              <Input
                size="large"
                prefix={<LockIcon size={14} />}
                type="password"
                placeholder={t('auth.placeholderPassword')}
              />
            </Form.Item>

            <div role="alert" className="text-danger max-w-[300px] pb-1">
              {lockedUntil ? (
                <LockedFor key={lockedUntil} until={lockedUntil} onEnd={unlock} />
              ) : (
                msg || (problem && t(signInProblem(problem)))
              )}
            </div>

            <Form.Item>
              <Button type="primary" htmlType="submit" className="w-full" loading={isLoading}>
                {t('auth.loginButtonText')}
              </Button>
            </Form.Item>

            {provider && (
              <>
                <Divider plain>{t('auth.external.or')}</Divider>
                <Form.Item>
                  <Button className="w-full" href={oidcStartPath}>
                    {t('auth.external.signIn', { name: provider })}
                  </Button>
                </Form.Item>
              </>
            )}

            <div className="flex justify-end pb-4 text-sm">
              <Tips />
            </div>
          </Form>
        )}
      </div>
    </>
  );
};
