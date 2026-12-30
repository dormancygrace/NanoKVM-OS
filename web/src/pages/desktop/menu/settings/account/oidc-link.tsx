import { useCallback, useEffect, useState } from 'react';
import { useAuth } from '@/contexts/auth.ts';
import { Alert, Button, message, Modal, Popconfirm } from 'antd';
import { useTranslation } from 'react-i18next';
import { useSearchParams } from 'react-router-dom';

import {
  confirmOidcLink,
  getOidcLink,
  OidcLinkState,
  removeOidcLink,
  startOidcLink
} from '@/api/external-sign-in.ts';
import { isHandledRequestError } from '@/lib/request-error.ts';
import { signInProblem } from '@/lib/sign-in-problem.ts';
import { SettingRow } from '@/components/ui/settings.tsx';

/*
 * Links an account of the device to a person at the OpenID Connect provider,
 * who can then sign in to it there. The password is confirmed first (the
 * server asks for it); then the person signs in at the provider, comes back
 * here (pages/auth/linked) and says whether the name is theirs.
 */
export const OidcLink = ({ onChange }: { onChange: () => void }) => {
  const { t } = useTranslation();
  const { account } = useAuth();
  const [messageApi, contextHolder] = message.useMessage();
  const [searchParams, setSearchParams] = useSearchParams();
  // What the way back from the provider brought, read once.
  const [back] = useState(() => ({
    problem: searchParams.get('sso') ?? '',
    asked: searchParams.has('link')
  }));
  const [link, setLink] = useState<OidcLinkState>();
  const [problem, setProblem] = useState(back.problem);
  const [asking, setAsking] = useState(back.asked);
  const [busy, setBusy] = useState(false);

  const load = useCallback(async () => {
    try {
      const rsp = await getOidcLink();
      if (rsp.code === 0) setLink(rsp.data);
      return rsp.data;
    } catch {
      // An older server: no row.
    }
  }, []);

  useEffect(() => {
    void load().then((state) => {
      // Back from the provider, but too late for the yes.
      if (back.asked && state && !state.candidate && !state.linked) setProblem('expired');
    });
  }, [load, back]);

  useEffect(() => {
    if (searchParams.has('sso') || searchParams.has('link')) {
      setSearchParams({}, { replace: true });
    }
  }, [searchParams, setSearchParams]);

  async function run(action: () => Promise<void>) {
    setBusy(true);
    setProblem('');
    try {
      await action();
    } catch (error) {
      // Not when the password was asked for and not given.
      if (!isHandledRequestError(error)) setProblem('failed');
    } finally {
      setBusy(false);
    }
  }

  const start = () =>
    run(async () => {
      const rsp = await startOidcLink();
      if (rsp.code !== 0) return setProblem(rsp.msg);
      window.location.assign(rsp.data.url);
    });

  const confirm = (id: string) =>
    run(async () => {
      const rsp = await confirmOidcLink(id);
      setAsking(false);
      if (rsp.code !== 0) setProblem(rsp.msg);
      else messageApi.success(t('settings.account.oidcLink.done'));
      await load();
      onChange();
    });

  const remove = () =>
    run(async () => {
      const rsp = await removeOidcLink();
      if (rsp.code !== 0) setProblem('failed');
      await load();
      onChange();
    });

  const alert = problem && <Alert type="error" showIcon title={t(signInProblem(problem))} />;
  if (!link || (!link.provider && !link.linked)) return alert || null;
  const provider = link.provider ?? 'OpenID Connect';
  const candidate = asking ? link.candidate : undefined;

  return (
    <>
      {contextHolder}
      <SettingRow
        label={t('settings.account.oidcLink.label', { provider })}
        description={
          link.linked
            ? t('settings.account.oidcLink.on', { name: link.linked })
            : t('settings.account.oidcLink.off')
        }
      >
        {link.linked ? (
          <Popconfirm
            title={t('settings.account.oidcLink.unlinkConfirm')}
            okText={t('settings.account.okBtn')}
            cancelText={t('settings.account.cancelBtn')}
            onConfirm={remove}
          >
            <Button loading={busy}>{t('settings.account.oidcLink.unlink')}</Button>
          </Popconfirm>
        ) : (
          <Button loading={busy} onClick={start}>
            {t('settings.account.oidcLink.link')}
          </Button>
        )}
      </SettingRow>
      {alert}

      <Modal
        open={!!candidate}
        title={t('settings.account.oidcLink.confirmTitle')}
        okText={t('settings.account.oidcLink.link')}
        cancelText={t('auth.cancel')}
        okButtonProps={{ loading: busy }}
        onOk={() => candidate && void confirm(candidate.id)}
        onCancel={() => setAsking(false)}
      >
        <p className="m-0">
          {t('settings.account.oidcLink.confirm', {
            provider,
            name: candidate?.name,
            username: account.username
          })}
        </p>
        <p className="text-fg-muted mt-2 mb-0 text-sm">
          {t('settings.account.oidcLink.confirmHint')}
        </p>
      </Modal>
    </>
  );
};
