import { useCallback, useEffect, useState } from 'react';
import { useAuth } from '@/contexts/auth.ts';
import { Alert, Button, Form, Input, message, Modal, Popconfirm, Select, Switch } from 'antd';
import { useTranslation } from 'react-i18next';

import * as api from '@/api/auth.ts';
import { parseRole, User, UserRole } from '@/api/auth.ts';
import { removeUserOidcLink } from '@/api/external-sign-in.ts';
import { notifyAuthExpired } from '@/lib/auth-events.ts';
import { Panel, SettingsSection } from '@/components/ui/settings.tsx';
import { UsernameHint } from '@/components/username-hint.tsx';

type CreateValues = {
  username: string;
  password: string;
  role: UserRole;
};

type PasswordValues = {
  password: string;
};

type UsernameValues = {
  username: string;
};

export const Users = () => {
  const { t } = useTranslation();
  const roleOptions: { value: UserRole; label: string }[] = [
    { value: 'admin', label: t('settings.account.roles.admin') },
    { value: 'user', label: t('settings.account.roles.user') },
    { value: 'viewer', label: t('settings.account.roles.viewer') }
  ];
  const { account } = useAuth();
  const [messageApi, contextHolder] = message.useMessage();
  const [createForm] = Form.useForm<CreateValues>();
  const [passwordForm] = Form.useForm<PasswordValues>();
  const [usernameForm] = Form.useForm<UsernameValues>();

  const [users, setUsers] = useState<User[]>([]);
  const [isLoading, setIsLoading] = useState(false);
  const [loadFailed, setLoadFailed] = useState(false);
  const [isCreateOpen, setIsCreateOpen] = useState(false);
  const [passwordUser, setPasswordUser] = useState<string | null>(null);
  const [usernameUser, setUsernameUser] = useState<User | null>(null);

  const loadUsers = useCallback(async () => {
    setIsLoading(true);
    try {
      const rsp = await api.getUsers();
      if (rsp.code !== 0) {
        throw new Error(rsp.msg);
      }

      const data = Array.isArray(rsp.data) ? rsp.data : rsp.data?.users;
      setUsers(
        (Array.isArray(data) ? data : []).map((user: User) => ({
          username: user.username,
          role: parseRole(user.role),
          enabled: user.enabled !== false,
          systemAccount: user.systemAccount === true,
          totpEnabled: user.totpEnabled === true,
          origin: user.origin,
          oidcLink: user.oidcLink
        }))
      );
      setLoadFailed(false);
    } catch {
      setLoadFailed(true);
    } finally {
      setIsLoading(false);
    }
  }, []);

  useEffect(() => {
    loadUsers();
  }, [loadUsers]);

  async function createUser(values: CreateValues) {
    setIsLoading(true);
    try {
      const rsp = await api.createUser(values.username, values.password, values.role);
      if (rsp.code !== 0) throw new Error(rsp.msg);

      setIsCreateOpen(false);
      createForm.resetFields();
      messageApi.success(t('settings.account.users.created'));
      await loadUsers();
    } catch {
      messageApi.error(t('settings.account.users.saveFailed'));
      setIsLoading(false);
    }
  }

  async function updateUser(user: User, changes: Partial<Pick<User, 'role' | 'enabled'>>) {
    setIsLoading(true);
    try {
      const rsp = await api.updateUser(user.username, changes);
      if (rsp.code !== 0) throw new Error(rsp.msg);
      await loadUsers();
    } catch {
      messageApi.error(t('settings.account.users.saveFailed'));
      setIsLoading(false);
    }
  }

  async function renameUser(values: UsernameValues) {
    if (!usernameUser) return;
    if (values.username === usernameUser.username) {
      setUsernameUser(null);
      usernameForm.resetFields();
      return;
    }
    setIsLoading(true);
    try {
      const rsp = await api.updateUser(usernameUser.username, { username: values.username });
      if (rsp.code !== 0) throw new Error(rsp.msg);
      setUsernameUser(null);
      usernameForm.resetFields();
      messageApi.success(t('settings.account.users.usernameUpdated'));
      if (usernameUser.username === account.username) {
        notifyAuthExpired();
        return;
      }
      await loadUsers();
    } catch {
      messageApi.error(t('settings.account.users.saveFailed'));
      setIsLoading(false);
    }
  }

  async function deleteUser(username: string) {
    setIsLoading(true);
    try {
      const rsp = await api.deleteUser(username);
      if (rsp.code !== 0) throw new Error(rsp.msg);
      messageApi.success(t('settings.account.users.deleted'));
      await loadUsers();
    } catch {
      messageApi.error(t('settings.account.users.deleteFailed'));
      setIsLoading(false);
    }
  }

  async function resetTOTP(username: string) {
    setIsLoading(true);
    try {
      const rsp = await api.resetUserTOTP(username);
      if (rsp.code !== 0) throw new Error(rsp.msg);
      messageApi.success(t('settings.account.users.totpReset'));
      await loadUsers();
    } catch {
      messageApi.error(t('settings.account.users.saveFailed'));
      setIsLoading(false);
    }
  }

  async function unlink(username: string) {
    setIsLoading(true);
    try {
      const rsp = await removeUserOidcLink(username);
      if (rsp.code !== 0) throw new Error(rsp.msg);
      await loadUsers();
    } catch {
      messageApi.error(t('settings.account.users.saveFailed'));
      setIsLoading(false);
    }
  }

  async function resetPassword(values: PasswordValues) {
    if (!passwordUser) return;
    setIsLoading(true);
    try {
      const rsp = await api.resetUserPassword(passwordUser, values.password);
      if (rsp.code !== 0) throw new Error(rsp.msg);
      setPasswordUser(null);
      passwordForm.resetFields();
      messageApi.success(t('settings.account.users.passwordUpdated'));
    } catch {
      messageApi.error(t('settings.account.users.saveFailed'));
    } finally {
      setIsLoading(false);
    }
  }

  return (
    <>
      {contextHolder}
      <SettingsSection
        title={t('settings.account.users.title')}
        actions={
          <Button type="primary" onClick={() => setIsCreateOpen(true)}>
            {t('settings.account.users.create')}
          </Button>
        }
      >
        {loadFailed && (
          <Alert type="error" showIcon message={t('settings.account.users.loadFailed')} />
        )}
        {users.length > 0 && (
          <Panel flush>
            <ul className="divide-line m-0 list-none divide-y p-0">
              {users.map((user) => {
                const isSelf = user.username === account.username;
                const isProtected = isSelf || user.systemAccount;
                // The name, the role and the password are kept elsewhere.
                const isExternal = !!user.origin;
                const canRename = !isExternal && (!user.systemAccount || isSelf);
                return (
                  <li key={user.username} className="flex flex-wrap items-center gap-2 px-4 py-3">
                    <span className="min-w-32 flex-1 truncate">
                      {user.username}
                      {user.systemAccount && (
                        <span className="text-fg-muted ml-2 text-xs">
                          {t('settings.account.users.deviceOwner')}
                        </span>
                      )}
                      {user.origin && (
                        <span className="text-fg-muted ml-2 text-xs">
                          {user.origin === 'ldap' ? 'LDAP' : 'OpenID Connect'}
                        </span>
                      )}
                      {user.oidcLink && (
                        <span className="text-fg-muted ml-2 text-xs">
                          {t('settings.account.users.linked', { name: user.oidcLink })}
                        </span>
                      )}
                      {user.totpEnabled && (
                        <span className="text-fg-muted ml-2 text-xs">
                          {t('settings.account.users.totpOn')}
                        </span>
                      )}
                    </span>
                    <Select<UserRole>
                      className="w-28"
                      value={user.role}
                      disabled={isLoading || isProtected || isExternal}
                      options={roleOptions}
                      onChange={(role) => updateUser(user, { role })}
                    />
                    <Switch
                      aria-label={t('settings.account.users.enableUser', {
                        username: user.username
                      })}
                      checked={user.enabled}
                      disabled={isLoading || isProtected}
                      checkedChildren={t('settings.account.users.enabled')}
                      unCheckedChildren={t('settings.account.users.disabled')}
                      onChange={(enabled) => updateUser(user, { enabled })}
                    />
                    <Button
                      size="small"
                      disabled={isLoading || !canRename}
                      onClick={() => {
                        usernameForm.setFieldsValue({ username: user.username });
                        setUsernameUser(user);
                      }}
                    >
                      {t('settings.account.users.rename')}
                    </Button>
                    <Button
                      size="small"
                      disabled={isLoading || isProtected || isExternal}
                      onClick={() => setPasswordUser(user.username)}
                    >
                      {t('settings.account.users.resetPassword')}
                    </Button>
                    {user.oidcLink && !isProtected && (
                      <Popconfirm
                        title={t('settings.account.users.unlinkConfirm')}
                        okText={t('settings.account.okBtn')}
                        cancelText={t('settings.account.cancelBtn')}
                        onConfirm={() => unlink(user.username)}
                      >
                        <Button size="small" disabled={isLoading}>
                          {t('settings.account.oidcLink.unlink')}
                        </Button>
                      </Popconfirm>
                    )}
                    {user.totpEnabled && (
                      <Popconfirm
                        title={t('settings.account.users.resetTotpConfirm')}
                        okText={t('settings.account.okBtn')}
                        cancelText={t('settings.account.cancelBtn')}
                        disabled={isProtected}
                        onConfirm={() => resetTOTP(user.username)}
                      >
                        <Button size="small" disabled={isLoading || isProtected}>
                          {t('settings.account.users.resetTotp')}
                        </Button>
                      </Popconfirm>
                    )}
                    <Popconfirm
                      title={t(
                        isExternal
                          ? 'settings.account.users.deleteExternalConfirm'
                          : 'settings.account.users.deleteConfirm'
                      )}
                      okButtonProps={{ danger: true }}
                      okText={t('settings.account.okBtn')}
                      cancelText={t('settings.account.cancelBtn')}
                      disabled={isProtected}
                      onConfirm={() => deleteUser(user.username)}
                    >
                      <Button danger size="small" disabled={isLoading || isProtected}>
                        {t('settings.account.users.delete')}
                      </Button>
                    </Popconfirm>
                  </li>
                );
              })}
            </ul>
          </Panel>
        )}
      </SettingsSection>

      <Modal
        title={t('settings.account.users.rename')}
        open={!!usernameUser}
        footer={null}
        destroyOnHidden
        onCancel={() => setUsernameUser(null)}
      >
        <Form<UsernameValues> form={usernameForm} layout="vertical" onFinish={renameUser}>
          <Form.Item
            name="username"
            label={t('auth.placeholderUsername')}
            rules={[
              { required: true, message: t('auth.noEmptyUsername') },
              { pattern: /^[A-Za-z0-9][A-Za-z0-9_.-]{0,31}$/, message: t('auth.illegalUsername') }
            ]}
          >
            <Input autoComplete="username" />
          </Form.Item>
          <Button type="primary" htmlType="submit" loading={isLoading} className="w-full">
            {t('auth.ok')}
          </Button>
        </Form>
      </Modal>

      <Modal
        title={t('settings.account.users.create')}
        open={isCreateOpen}
        footer={null}
        destroyOnHidden
        onCancel={() => setIsCreateOpen(false)}
      >
        <Form<CreateValues>
          form={createForm}
          layout="vertical"
          initialValues={{ role: 'user' }}
          onFinish={createUser}
        >
          <Form.Item
            name="username"
            label={t('auth.placeholderUsername')}
            rules={[
              { required: true, message: t('auth.noEmptyUsername') },
              { pattern: /^[A-Za-z0-9][A-Za-z0-9_.-]{0,31}$/, message: t('auth.illegalUsername') }
            ]}
          >
            <Input autoComplete="off" />
          </Form.Item>
          <Form.Item
            name="password"
            label={t('auth.placeholderPassword')}
            rules={[
              { required: true, message: t('auth.noEmptyPassword') },
              { min: 8, max: 72, message: t('auth.passwordLength') }
            ]}
          >
            <Input.Password autoComplete="new-password" />
          </Form.Item>
          <Form.Item name="role" label={t('settings.account.role')}>
            <Select options={roleOptions} />
          </Form.Item>
          <Button type="primary" htmlType="submit" loading={isLoading} className="w-full">
            {t('settings.account.users.create')}
          </Button>
        </Form>
      </Modal>

      <Modal
        title={t('settings.account.users.resetPassword')}
        open={!!passwordUser}
        footer={null}
        destroyOnHidden
        onCancel={() => setPasswordUser(null)}
      >
        <Form<PasswordValues> form={passwordForm} layout="vertical" onFinish={resetPassword}>
          <UsernameHint username={passwordUser ?? ''} />
          <Form.Item
            name="password"
            label={t('auth.placeholderPassword')}
            rules={[
              { required: true, message: t('auth.noEmptyPassword') },
              { min: 8, max: 72, message: t('auth.passwordLength') }
            ]}
          >
            <Input.Password autoComplete="new-password" />
          </Form.Item>
          <Button type="primary" htmlType="submit" loading={isLoading} className="w-full">
            {t('auth.ok')}
          </Button>
        </Form>
      </Modal>
    </>
  );
};
