import { ReactNode, useCallback, useEffect, useState } from 'react';
import { Alert, Button, Checkbox, Input, InputNumber, Select, Switch } from 'antd';
import { CopyIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import {
  getExternalSignIn,
  setLdap,
  setOidc,
  testLdap,
  testOidc,
  type ExternalRoles,
  type ExternalSignIn,
  type LdapSettings,
  type LdapTest,
  type OidcSettings
} from '@/api/external-sign-in.ts';
import { writeClipboardText } from '@/lib/clipboard.ts';
import { Fold, IconButton, Panel, SettingRow, SettingsSection } from '@/components/ui/settings.tsx';

const activeDirectoryFilter = '(&(objectClass=user)(sAMAccountName={username}))';

type Answer = { type: 'success' | 'warning' | 'error'; title: string; detail?: ReactNode };

const errorText = (err: unknown) => (err instanceof Error ? err.message : String(err));

const rolesMissing = (roles: ExternalRoles) =>
  !roles.otherwise && roles.admin.length + roles.user.length + roles.viewer.length === 0;

const useTexts = () => {
  const { t } = useTranslation();
  return (key: string, values: Record<string, string> = {}) =>
    t(`settings.externalSignIn.${key}`, values);
};

type TextRowProps = {
  id: string;
  label: string;
  description?: ReactNode;
  value: string;
  placeholder?: string;
  onChange: (value: string) => void;
};

const TextRow = ({ id, label, description, value, placeholder, onChange }: TextRowProps) => (
  <SettingRow label={label} description={description} htmlFor={id} stacked>
    <Input
      id={id}
      value={value}
      placeholder={placeholder}
      autoComplete="off"
      spellCheck={false}
      onChange={(e) => onChange(e.target.value)}
    />
  </SettingRow>
);

// A password the device keeps: what is typed replaces it, and it is never shown.
const SecretRow = ({
  id,
  label,
  description,
  kept,
  value,
  onChange
}: Omit<TextRowProps, 'value'> & { kept: boolean; value?: string }) => {
  const tr = useTexts();
  return (
    <SettingRow label={label} description={description} htmlFor={id} stacked>
      <Input.Password
        id={id}
        value={value ?? ''}
        placeholder={kept ? tr('kept') : undefined}
        autoComplete="new-password"
        onChange={(e) => onChange(e.target.value)}
      />
    </SettingRow>
  );
};

const CertificateRow = ({
  id,
  value,
  onChange
}: { id: string } & Pick<TextRowProps, 'value' | 'onChange'>) => {
  const tr = useTexts();
  return (
    <SettingRow label={tr('ca')} description={tr('caHint')} htmlFor={id} stacked>
      <Input.TextArea
        id={id}
        value={value}
        rows={3}
        spellCheck={false}
        className="font-mono text-xs"
        placeholder="-----BEGIN CERTIFICATE-----"
        onChange={(e) => onChange(e.target.value)}
      />
    </SettingRow>
  );
};

const Roles = ({
  id,
  description,
  roles,
  onChange
}: {
  id: string;
  description: string;
  roles: ExternalRoles;
  onChange: (roles: ExternalRoles) => void;
}) => {
  const { t } = useTranslation();
  const tr = useTexts();
  return (
    <Panel className="space-y-4">
      <p className="text-fg-muted m-0 text-xs">{description}</p>
      {(['admin', 'user', 'viewer'] as const).map((role) => (
        <SettingRow
          key={role}
          label={t(`settings.account.roles.${role}`)}
          htmlFor={`${id}-${role}`}
          stacked
        >
          <Select
            id={`${id}-${role}`}
            mode="tags"
            className="w-full"
            value={roles[role]}
            open={false}
            suffixIcon={null}
            placeholder={tr('groupsPlaceholder')}
            onChange={(groups: string[]) => onChange({ ...roles, [role]: groups })}
          />
        </SettingRow>
      ))}
      <SettingRow label={tr('otherwise')} htmlFor={`${id}-otherwise`}>
        <Select
          id={`${id}-otherwise`}
          className="w-44"
          value={roles.otherwise}
          options={[
            { value: '', label: tr('noAccess') },
            { value: 'viewer', label: t('settings.account.roles.viewer') },
            { value: 'user', label: t('settings.account.roles.user') }
          ]}
          onChange={(otherwise) => onChange({ ...roles, otherwise })}
        />
      </SettingRow>
    </Panel>
  );
};

const AnswerAlert = ({ answer }: { answer?: Answer }) =>
  answer ? (
    <Alert type={answer.type} showIcon title={answer.title} description={answer.detail} />
  ) : null;

type SectionProps<T> = { saved: T; onSaved: (all: ExternalSignIn) => void };

const ldapPort = (security: LdapSettings['security']) => (security === 'ldaps' ? 636 : 389);

const Ldap = ({ saved, onSaved }: SectionProps<LdapSettings>) => {
  const { t } = useTranslation();
  const tr = useTexts();
  const [form, setForm] = useState(saved);
  const [busy, setBusy] = useState('');
  const [answer, setAnswer] = useState<Answer>();
  const [username, setUsername] = useState('');
  const [password, setPassword] = useState('');
  const set = (change: Partial<LdapSettings>) => setForm({ ...form, ...change });

  // The switch off takes effect at once; everything else waits for Save.
  const save = async (settings: LdapSettings) => {
    if (settings.enabled && rolesMissing(settings.roles)) {
      return setAnswer({ type: 'error', title: tr('rolesMissing') });
    }
    setBusy('save');
    try {
      const rsp = await setLdap(settings);
      if (rsp.code !== 0) return setAnswer({ type: 'error', title: rsp.msg });
      setForm(rsp.data.ldap);
      onSaved(rsp.data);
      setAnswer({ type: 'success', title: tr('saved') });
    } catch (err) {
      setAnswer({ type: 'error', title: errorText(err) });
    } finally {
      setBusy('');
    }
  };

  const describe = (test: LdapTest): Answer => {
    const detail = (
      <div className="space-y-1 text-xs break-words">
        {test.detail && <div>{test.detail}</div>}
        {test.dn && <div className="font-mono">{test.dn}</div>}
        {test.result === 'ok' && (
          <div>{test.groups.length ? tr('testGroups') : tr('testNoGroups')}</div>
        )}
        {test.groups.map((group) => (
          <div key={group} className="font-mono">
            {group}
          </div>
        ))}
      </div>
    );
    if (test.result !== 'ok') {
      return { type: 'error', title: tr(`test.${test.result}`), detail };
    }
    return test.role
      ? {
          type: 'success',
          title: tr('test.ok', { role: t(`settings.account.roles.${test.role}`) }),
          detail
        }
      : { type: 'warning', title: tr('test.noRole'), detail };
  };

  const check = async () => {
    if (rolesMissing(form.roles)) return setAnswer({ type: 'error', title: tr('rolesMissing') });
    setBusy('check');
    setAnswer(undefined);
    try {
      const rsp = await testLdap(username.trim(), password, form);
      setAnswer(rsp.code === 0 ? describe(rsp.data) : { type: 'error', title: rsp.msg });
    } catch (err) {
      setAnswer({ type: 'error', title: errorText(err) });
    } finally {
      setBusy('');
    }
  };

  return (
    <SettingsSection title="LDAP" description={tr('ldapHint')}>
      <SettingRow label={tr('ldapEnable')} htmlFor="ldap-enable">
        <Switch
          id="ldap-enable"
          checked={form.enabled}
          loading={busy === 'save'}
          onChange={(enabled) => {
            if (!enabled && saved.enabled) void save({ ...saved, enabled });
            else set({ enabled });
          }}
        />
      </SettingRow>
      {form.enabled && (
        <>
          <SettingRow label={tr('server')} htmlFor="ldap-server" stacked>
            <div className="flex flex-wrap gap-2">
              <Input
                id="ldap-server"
                className="min-w-48 flex-1"
                value={form.server}
                placeholder="ldap.example.com"
                spellCheck={false}
                onChange={(e) => set({ server: e.target.value.trim() })}
              />
              <Select
                aria-label={tr('security')}
                className="w-56"
                value={form.security}
                options={[
                  { value: 'ldaps', label: 'LDAPS' },
                  { value: 'starttls', label: 'StartTLS' },
                  { value: 'none', label: tr('securityNone') }
                ]}
                onChange={(security) =>
                  set({
                    security,
                    // The usual port follows, one that was typed stays.
                    port: [389, 636].includes(form.port) ? ldapPort(security) : form.port
                  })
                }
              />
              <InputNumber
                aria-label={tr('port')}
                min={1}
                max={65535}
                precision={0}
                value={form.port}
                onChange={(port) => set({ port: port ?? ldapPort(form.security) })}
              />
            </div>
          </SettingRow>
          {form.security === 'none' && (
            <Alert type="warning" showIcon title={tr('securityNoneHint')} />
          )}
          <TextRow
            id="ldap-base"
            label={tr('baseDn')}
            value={form.baseDn}
            placeholder="dc=example,dc=com"
            onChange={(baseDn) => set({ baseDn })}
          />
          <TextRow
            id="ldap-bind"
            label={tr('bindDn')}
            description={tr('bindDnHint')}
            value={form.bindDn}
            placeholder="cn=nanokvm,ou=services,dc=example,dc=com"
            onChange={(bindDn) => set({ bindDn })}
          />
          {form.bindDn && !form.bindDn.includes('{username}') && (
            <SecretRow
              id="ldap-bind-password"
              label={tr('bindPassword')}
              kept={
                form.bindPasswordSet && form.server === saved.server && form.bindDn === saved.bindDn
              }
              value={form.bindPassword}
              onChange={(bindPassword) => set({ bindPassword: bindPassword || undefined })}
            />
          )}
          <SettingRow
            label={tr('userFilter')}
            description={tr('userFilterHint')}
            htmlFor="ldap-filter"
            stacked
          >
            <div className="flex flex-wrap items-center gap-2">
              <Input
                id="ldap-filter"
                className="min-w-64 flex-1"
                value={form.userFilter}
                spellCheck={false}
                onChange={(e) => set({ userFilter: e.target.value })}
              />
              <Button onClick={() => set({ userFilter: '(uid={username})' })}>OpenLDAP</Button>
              <Button onClick={() => set({ userFilter: activeDirectoryFilter })}>
                Active Directory
              </Button>
            </div>
          </SettingRow>
          <Fold title={tr('more')}>
            <TextRow
              id="ldap-group-attribute"
              label={tr('groupAttribute')}
              description={tr('groupAttributeHint')}
              value={form.groupAttribute}
              onChange={(groupAttribute) => set({ groupAttribute })}
            />
            <TextRow
              id="ldap-group-filter"
              label={tr('groupFilter')}
              description={tr('groupFilterHint')}
              value={form.groupFilter}
              placeholder="(member={dn})"
              onChange={(groupFilter) => set({ groupFilter })}
            />
            <TextRow
              id="ldap-group-base"
              label={tr('groupBase')}
              value={form.groupBase}
              placeholder={form.baseDn}
              onChange={(groupBase) => set({ groupBase })}
            />
            {form.security !== 'none' && (
              <>
                <CertificateRow id="ldap-ca" value={form.ca} onChange={(ca) => set({ ca })} />
                <Checkbox
                  checked={form.skipVerify}
                  onChange={(e) => set({ skipVerify: e.target.checked })}
                >
                  {tr('skipVerify')}
                </Checkbox>
              </>
            )}
          </Fold>
          <Roles
            id="ldap-roles"
            description={tr('ldapRolesHint')}
            roles={form.roles}
            onChange={(roles) => set({ roles })}
          />
          <Panel className="space-y-3">
            <p className="text-fg-muted m-0 text-xs">{tr('testHint')}</p>
            <div className="flex flex-wrap gap-2">
              <Input
                aria-label={t('auth.placeholderUsername')}
                placeholder={t('auth.placeholderUsername')}
                className="min-w-36 flex-1"
                autoComplete="off"
                value={username}
                onChange={(e) => setUsername(e.target.value)}
              />
              <Input.Password
                aria-label={t('auth.placeholderPassword')}
                placeholder={t('auth.placeholderPassword')}
                className="min-w-36 flex-1"
                autoComplete="new-password"
                value={password}
                onChange={(e) => setPassword(e.target.value)}
                onPressEnter={() => username && password && void check()}
              />
              <Button
                disabled={!username.trim() || !password}
                loading={busy === 'check'}
                onClick={() => void check()}
              >
                {tr('check')}
              </Button>
            </div>
          </Panel>
        </>
      )}
      <AnswerAlert answer={answer} />
      {form.enabled && (
        <Button type="primary" loading={busy === 'save'} onClick={() => void save(form)}>
          {tr('save')}
        </Button>
      )}
    </SettingsSection>
  );
};

const Oidc = ({
  saved,
  redirectUri,
  onSaved
}: SectionProps<OidcSettings> & { redirectUri: string }) => {
  const tr = useTexts();
  const [form, setForm] = useState(saved);
  const [busy, setBusy] = useState('');
  const [answer, setAnswer] = useState<Answer>();
  const [copied, setCopied] = useState(false);
  const set = (change: Partial<OidcSettings>) => setForm({ ...form, ...change });

  const run = async (what: 'save' | 'check', settings: OidcSettings) => {
    if (settings.enabled && rolesMissing(settings.roles)) {
      return setAnswer({ type: 'error', title: tr('rolesMissing') });
    }
    setBusy(what);
    setAnswer(undefined);
    try {
      if (what === 'check') {
        const rsp = await testOidc(settings);
        return setAnswer(
          rsp.code === 0
            ? { type: 'success', title: tr('providerFound') }
            : { type: 'error', title: tr('providerNotFound'), detail: rsp.msg }
        );
      }
      const rsp = await setOidc(settings);
      if (rsp.code !== 0) return setAnswer({ type: 'error', title: rsp.msg });
      setForm(rsp.data.oidc);
      onSaved(rsp.data);
      setAnswer({ type: 'success', title: tr('saved') });
    } catch (err) {
      setAnswer({ type: 'error', title: errorText(err) });
    } finally {
      setBusy('');
    }
  };

  const copy = () =>
    void writeClipboardText(redirectUri).then(() => {
      setCopied(true);
      window.setTimeout(() => setCopied(false), 1500);
    });

  return (
    <SettingsSection title="OpenID Connect" description={tr('oidcHint')}>
      <SettingRow label={tr('oidcEnable')} htmlFor="oidc-enable">
        <Switch
          id="oidc-enable"
          checked={form.enabled}
          loading={busy === 'save'}
          onChange={(enabled) => {
            if (!enabled && saved.enabled) void run('save', { ...saved, enabled });
            else set({ enabled });
          }}
        />
      </SettingRow>
      {form.enabled && (
        <>
          <SettingRow
            label={tr('redirectUri')}
            description={tr('redirectUriHint')}
            htmlFor="oidc-redirect"
            stacked
          >
            <div className="flex items-center gap-1">
              <Input id="oidc-redirect" readOnly value={redirectUri} className="font-mono" />
              <IconButton
                label={tr(copied ? 'copied' : 'copy')}
                icon={<CopyIcon size={16} />}
                onClick={copy}
              />
            </div>
          </SettingRow>
          <TextRow
            id="oidc-issuer"
            label={tr('issuer')}
            description={tr('issuerHint')}
            value={form.issuer}
            placeholder="https://sso.example.com/realms/home"
            onChange={(issuer) => set({ issuer: issuer.trim() })}
          />
          <TextRow
            id="oidc-client"
            label={tr('clientId')}
            value={form.clientId}
            onChange={(clientId) => set({ clientId: clientId.trim() })}
          />
          <SecretRow
            id="oidc-secret"
            label={tr('clientSecret')}
            description={tr('clientSecretHint')}
            kept={
              form.clientSecretSet &&
              form.issuer === saved.issuer &&
              form.clientId === saved.clientId
            }
            value={form.clientSecret}
            onChange={(clientSecret) => set({ clientSecret: clientSecret || undefined })}
          />
          <TextRow
            id="oidc-name"
            label={tr('name')}
            description={tr('nameHint')}
            value={form.name}
            placeholder="OpenID Connect"
            onChange={(name) => set({ name })}
          />
          <Fold title={tr('more')}>
            <TextRow
              id="oidc-scopes"
              label={tr('scopes')}
              description={tr('scopesHint')}
              value={form.scopes}
              onChange={(scopes) => set({ scopes })}
            />
            <TextRow
              id="oidc-username-claim"
              label={tr('usernameClaim')}
              value={form.usernameClaim}
              onChange={(usernameClaim) => set({ usernameClaim: usernameClaim.trim() })}
            />
            <TextRow
              id="oidc-groups-claim"
              label={tr('groupsClaim')}
              description={tr('groupsClaimHint')}
              value={form.groupsClaim}
              onChange={(groupsClaim) => set({ groupsClaim: groupsClaim.trim() })}
            />
            <CertificateRow id="oidc-ca" value={form.ca} onChange={(ca) => set({ ca })} />
          </Fold>
          <Roles
            id="oidc-roles"
            description={tr('oidcRolesHint')}
            roles={form.roles}
            onChange={(roles) => set({ roles })}
          />
        </>
      )}
      <AnswerAlert answer={answer} />
      {form.enabled && (
        <div className="flex flex-wrap gap-2">
          <Button type="primary" loading={busy === 'save'} onClick={() => void run('save', form)}>
            {tr('save')}
          </Button>
          <Button loading={busy === 'check'} onClick={() => void run('check', form)}>
            {tr('checkProvider')}
          </Button>
        </div>
      )}
    </SettingsSection>
  );
};

// System > Users and security: accounts of an LDAP directory and of an OpenID
// Connect provider, beside the device's own.
export const ExternalSignInPage = () => {
  const tr = useTexts();
  const [all, setAll] = useState<ExternalSignIn>();
  const [error, setError] = useState('');

  const load = useCallback(() => {
    getExternalSignIn()
      .then((rsp) => {
        if (rsp.code !== 0) return setError(rsp.msg);
        setAll(rsp.data);
      })
      .catch((err: unknown) => setError(errorText(err)));
  }, []);
  useEffect(load, [load]);

  if (!all) return error ? <Alert type="error" showIcon title={error} /> : null;
  return (
    <div className="space-y-6">
      <p className="text-fg-muted m-0 text-sm">{tr('description')}</p>
      <Ldap saved={all.ldap} onSaved={setAll} />
      <Oidc saved={all.oidc} redirectUri={all.redirectUri} onSaved={setAll} />
    </div>
  );
};
