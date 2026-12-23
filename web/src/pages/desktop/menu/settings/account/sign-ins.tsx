import { useCallback, useEffect, useState } from 'react';
import { useAuth } from '@/contexts/auth.ts';
import { Button, Popconfirm, Tag } from 'antd';
import { useTranslation } from 'react-i18next';

import * as api from '@/api/auth.ts';
import type { SignIn } from '@/api/auth.ts';
import { showRequestError } from '@/lib/show-request-error.ts';
import { browserName, systemName } from '@/lib/user-agent.ts';
import { pollWhileVisible } from '@/lib/visible-poll.ts';
import { Panel, SettingsSection } from '@/components/ui/settings.tsx';

// A sign-in used this recently counts as in use, open connections or not.
const IN_USE_SECONDS = 60;

// Where the account is signed in (every account, for an administrator), with a
// way to end each one. The own sign-in ends with the sign-out below. Nothing
// is shown with authentication disabled: there are no sign-ins.
export const SignIns = () => {
  const { t, i18n } = useTranslation();
  const { account } = useAuth();
  const [signIns, setSignIns] = useState<SignIn[]>([]);
  const [isEnding, setIsEnding] = useState(false);

  const load = useCallback(async () => {
    const rsp = await api.getSignIns().catch(() => null);
    if (rsp?.code === 0 && rsp.data) setSignIns(rsp.data.signIns);
  }, []);

  useEffect(() => {
    load();
    return pollWhileVisible(load, 15000);
  }, [load]);

  if (signIns.length === 0) return null;

  const relative = new Intl.RelativeTimeFormat(i18n.language, { numeric: 'auto' });
  const date = new Intl.DateTimeFormat(i18n.language, { dateStyle: 'medium', timeStyle: 'short' });

  // The device's clock may differ from the browser's: this page's own request is
  // its present.
  const now = signIns.find((signIn) => signIn.current)?.seen ?? Date.now() / 1000;

  function lastUse(signIn: SignIn) {
    const seconds = now - signIn.seen;
    if (signIn.connections > 0 || seconds < IN_USE_SECONDS) {
      return t('settings.account.signIns.inUse');
    }
    const [value, unit] =
      seconds < 3600
        ? ([seconds / 60, 'minute'] as const)
        : seconds < 86400
          ? ([seconds / 3600, 'hour'] as const)
          : ([seconds / 86400, 'day'] as const);
    return t('settings.account.signIns.lastUse', {
      time: relative.format(-Math.round(value), unit)
    });
  }

  async function end(request: () => ReturnType<typeof api.endOtherSignIns>) {
    setIsEnding(true);
    try {
      const rsp = await request();
      if (rsp.code !== 0) showRequestError(rsp, 'settings.account.signIns.failed');
    } catch (error) {
      showRequestError(error, 'settings.account.signIns.failed');
    } finally {
      setIsEnding(false);
      await load();
    }
  }

  const hasOthers = signIns.some((s) => !s.current && s.username === account.username);

  return (
    <SettingsSection
      title={t('settings.account.signIns.title')}
      description={t('settings.account.signIns.description')}
      actions={
        hasOthers && (
          <Popconfirm
            placement="bottomRight"
            title={t('settings.account.signIns.endOthersConfirm')}
            okText={t('settings.account.okBtn')}
            cancelText={t('settings.account.cancelBtn')}
            onConfirm={() => end(api.endOtherSignIns)}
          >
            <Button disabled={isEnding}>{t('settings.account.signIns.endOthers')}</Button>
          </Popconfirm>
        )
      }
    >
      <Panel flush>
        <ul className="divide-line m-0 list-none divide-y p-0">
          {signIns.map((signIn) => {
            const client =
              [browserName(signIn.userAgent), systemName(signIn.userAgent)]
                .filter(Boolean)
                .join(', ') ||
              signIn.userAgent ||
              t('settings.account.signIns.unknownClient');
            return (
              <li key={signIn.id} className="flex items-center gap-3 px-4 py-3">
                <div className="min-w-0 flex-1">
                  <div className="flex flex-wrap items-center gap-x-2">
                    <span className="truncate" title={signIn.userAgent}>
                      {client}
                    </span>
                    {signIn.username !== account.username && (
                      <span className="text-fg-muted">{signIn.username}</span>
                    )}
                    {signIn.current && (
                      <Tag color="green" className="m-0 text-xs">
                        {t('settings.account.signIns.current')}
                      </Tag>
                    )}
                  </div>
                  <div className="text-fg-muted text-xs">
                    <span className="font-mono">{signIn.address}</span>
                    {' · '}
                    {lastUse(signIn)}
                    {signIn.signedIn > 0 && (
                      <>
                        {' · '}
                        {t('settings.account.signIns.since', {
                          time: date.format(signIn.signedIn * 1000)
                        })}
                      </>
                    )}
                  </div>
                </div>
                {!signIn.current && (
                  <Popconfirm
                    placement="bottomRight"
                    title={t('settings.account.signIns.endConfirm')}
                    okText={t('settings.account.okBtn')}
                    cancelText={t('settings.account.cancelBtn')}
                    onConfirm={() => end(() => api.endSignIn(signIn.id))}
                  >
                    <Button danger size="small" disabled={isEnding}>
                      {t('settings.account.signIns.end')}
                    </Button>
                  </Popconfirm>
                )}
              </li>
            );
          })}
        </ul>
      </Panel>
    </SettingsSection>
  );
};
