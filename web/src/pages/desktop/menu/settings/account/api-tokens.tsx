import { useCallback, useEffect, useState } from 'react';
import { useAuth } from '@/contexts/auth.ts';
import { Alert, Button, Form, Input, message, Modal, Popconfirm, Select } from 'antd';
import { useTranslation } from 'react-i18next';

import * as api from '@/api/auth.ts';
import type { ApiToken, UserRole } from '@/api/auth.ts';
import { writeClipboardText } from '@/lib/clipboard.ts';
import { showRequestError } from '@/lib/show-request-error.ts';
import { Panel, SettingsSection } from '@/components/ui/settings.tsx';

type CreateValues = { name: string; role: UserRole; days: number };

const roles: UserRole[] = ['viewer', 'user', 'admin'];
const lifetimes = [30, 90, 365, 0];

// Tokens for programs that use the API without a password, with their own role
// and last day. The text of a token is shown once, when it is made.
export const ApiTokens = () => {
  const { t, i18n } = useTranslation();
  const { account } = useAuth();
  const [messageApi, contextHolder] = message.useMessage();
  const [form] = Form.useForm<CreateValues>();
  const [tokens, setTokens] = useState<ApiToken[]>([]);
  const [isCreateOpen, setIsCreateOpen] = useState(false);
  const [isBusy, setIsBusy] = useState(false);
  const [created, setCreated] = useState('');

  const load = useCallback(async () => {
    const rsp = await api.getApiTokens().catch(() => null);
    if (rsp?.code === 0 && rsp.data) setTokens(rsp.data.tokens);
  }, []);

  useEffect(() => {
    load();
  }, [load]);

  const date = new Intl.DateTimeFormat(i18n.language, { dateStyle: 'medium' });
  // The account's own role is the highest its tokens can have.
  const allowedRoles = roles.slice(0, roles.indexOf(account.role) + 1);

  async function create({ name, role, days }: CreateValues) {
    setIsBusy(true);
    try {
      const rsp = await api.createApiToken(name.trim(), role, days);
      if (rsp.code !== 0 || !rsp.data) {
        showRequestError(rsp, 'settings.account.apiTokens.createFailed');
        return;
      }
      setIsCreateOpen(false);
      form.resetFields();
      setCreated(rsp.data.token);
      await load();
    } catch (error) {
      showRequestError(error, 'settings.account.apiTokens.createFailed');
    } finally {
      setIsBusy(false);
    }
  }

  async function remove(id: string) {
    setIsBusy(true);
    try {
      const rsp = await api.deleteApiToken(id);
      if (rsp.code !== 0) showRequestError(rsp, 'settings.account.apiTokens.deleteFailed');
      await load();
    } catch (error) {
      showRequestError(error, 'settings.account.apiTokens.deleteFailed');
    } finally {
      setIsBusy(false);
    }
  }

  async function copy() {
    try {
      await writeClipboardText(created);
      messageApi.success(t('settings.account.totp.copied'));
    } catch (error) {
      showRequestError(error, 'settings.account.apiTokens.copyFailed');
    }
  }

  function details(token: ApiToken) {
    const isExpired = token.expires > 0 && token.expires * 1000 <= Date.now();
    return [
      t(`settings.account.roles.${token.role}`),
      token.expires === 0
        ? t('settings.account.apiTokens.noExpiry')
        : t(`settings.account.apiTokens.${isExpired ? 'expired' : 'expires'}`, {
            date: date.format(token.expires * 1000)
          }),
      token.used === 0
        ? t('settings.account.apiTokens.unused')
        : t('settings.account.apiTokens.used', {
            date: date.format(token.used * 1000),
            address: token.address
          })
    ].join(' · ');
  }

  return (
    <>
      {contextHolder}
      <SettingsSection
        title={t('settings.account.apiTokens.title')}
        description={
          <>
            {t('settings.account.apiTokens.description')}{' '}
            <a href="/openapi.json" target="_blank" rel="noreferrer">
              {t('settings.account.apiTokens.openapi')}
            </a>
          </>
        }
        actions={
          <Button onClick={() => setIsCreateOpen(true)}>
            {t('settings.account.apiTokens.create')}
          </Button>
        }
      >
        {tokens.length > 0 && (
          <Panel flush>
            <ul className="divide-line m-0 list-none divide-y p-0">
              {tokens.map((token) => (
                <li key={token.id} className="flex items-center gap-3 px-4 py-3">
                  <div className="min-w-0 flex-1">
                    <div className="flex flex-wrap items-center gap-x-2">
                      <span className="[overflow-wrap:anywhere]">{token.name}</span>
                      {token.username !== account.username && (
                        <span className="text-fg-muted">{token.username}</span>
                      )}
                    </div>
                    <div className="text-fg-muted text-xs">{details(token)}</div>
                  </div>
                  <Popconfirm
                    placement="bottomRight"
                    title={t('settings.account.apiTokens.deleteConfirm')}
                    okText={t('settings.account.okBtn')}
                    cancelText={t('settings.account.cancelBtn')}
                    onConfirm={() => remove(token.id)}
                  >
                    <Button danger size="small" disabled={isBusy}>
                      {t('settings.account.users.delete')}
                    </Button>
                  </Popconfirm>
                </li>
              ))}
            </ul>
          </Panel>
        )}
      </SettingsSection>

      <Modal
        title={t('settings.account.apiTokens.create')}
        open={isCreateOpen}
        footer={null}
        destroyOnHidden
        onCancel={() => setIsCreateOpen(false)}
      >
        <Form<CreateValues>
          form={form}
          layout="vertical"
          initialValues={{ role: 'viewer', days: 90 }}
          onFinish={create}
        >
          <Form.Item
            name="name"
            label={t('settings.account.apiTokens.name')}
            rules={[
              {
                required: true,
                whitespace: true,
                message: t('settings.account.apiTokens.nameRequired')
              }
            ]}
          >
            <Input
              maxLength={32}
              autoComplete="off"
              placeholder={t('settings.account.apiTokens.namePlaceholder')}
            />
          </Form.Item>
          <Form.Item name="role" label={t('settings.account.role')}>
            <Select
              options={allowedRoles.map((role) => ({
                value: role,
                label: t(`settings.account.roles.${role}`)
              }))}
            />
          </Form.Item>
          <Form.Item name="days" label={t('settings.account.apiTokens.lifetime')}>
            <Select
              options={lifetimes.map((days) => ({
                value: days,
                label:
                  days === 0
                    ? t('settings.account.apiTokens.noExpiry')
                    : t('settings.account.apiTokens.days', { days })
              }))}
            />
          </Form.Item>
          <Button type="primary" htmlType="submit" loading={isBusy} className="w-full">
            {t('settings.account.apiTokens.create')}
          </Button>
        </Form>
      </Modal>

      <Modal
        title={t('settings.account.apiTokens.createdTitle')}
        open={created !== ''}
        maskClosable={false}
        cancelButtonProps={{ style: { display: 'none' } }}
        okText={t('settings.account.apiTokens.saved')}
        onOk={() => setCreated('')}
        onCancel={() => setCreated('')}
      >
        <div className="space-y-3">
          <Alert type="warning" showIcon message={t('settings.account.apiTokens.once')} />
          <div className="flex items-start gap-2">
            <code className="bg-tint/10 rounded-control min-w-0 flex-1 p-2 text-sm break-all">
              {created}
            </code>
            <Button onClick={copy}>{t('settings.account.totp.copyCodes')}</Button>
          </div>
        </div>
      </Modal>
    </>
  );
};
