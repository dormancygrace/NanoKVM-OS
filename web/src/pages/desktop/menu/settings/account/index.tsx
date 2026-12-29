import { useState } from 'react';
import { useAuth } from '@/contexts/auth.ts';
import { Button } from 'antd';
import { useTranslation } from 'react-i18next';
import { useNavigate } from 'react-router-dom';

import { SettingRow, SettingsSection } from '@/components/ui/settings.tsx';

import { ApiTokens } from './api-tokens.tsx';
import { Logout } from './logout.tsx';
import { OidcLink } from './oidc-link.tsx';
import { SignIns } from './sign-ins.tsx';
import { TwoFactor } from './two-factor.tsx';
import { Users } from './users.tsx';

export const Account = () => {
  const { t } = useTranslation();
  const navigate = useNavigate();
  const { account } = useAuth();
  // The lists below show the link and the sign-ins that end with it.
  const [linkChanges, setLinkChanges] = useState(0);

  function changePassword() {
    navigate('/auth/password');
  }

  return (
    <div className="space-y-6">
      <SettingsSection>
        <SettingRow label={t('settings.account.webAccount')}>
          <span>{account.username}</span>
        </SettingRow>

        <SettingRow label={t('settings.account.role')}>
          <span>{t(`settings.account.roles.${account.role}`)}</span>
        </SettingRow>

        {account.origin ? (
          <SettingRow
            label={t('settings.account.origin.label')}
            description={t(`settings.account.origin.${account.origin}Hint`)}
          >
            <span>{account.origin === 'ldap' ? 'LDAP' : 'OpenID Connect'}</span>
          </SettingRow>
        ) : (
          <>
            <SettingRow label={t('settings.account.password')}>
              <Button type="primary" onClick={changePassword}>
                {t('settings.account.updateBtn')}
              </Button>
            </SettingRow>
            <OidcLink onChange={() => setLinkChanges((n) => n + 1)} />
          </>
        )}
      </SettingsSection>

      {/* A provider asks for its own second factor. */}
      {account.origin !== 'oidc' && <TwoFactor />}

      <SignIns key={`sign-ins-${linkChanges}`} />

      <ApiTokens />

      {account.role === 'admin' && <Users key={`users-${linkChanges}`} />}

      <Logout />
    </div>
  );
};
