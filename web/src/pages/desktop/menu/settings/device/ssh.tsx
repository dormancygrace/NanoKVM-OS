import { useEffect, useState } from 'react';
import { Alert, Button, Form, Input, InputNumber, message, Modal, Switch } from 'antd';
import { useTranslation } from 'react-i18next';

import * as api from '@/api/vm.ts';
import { showRequestError } from '@/lib/show-request-error.ts';
import { SettingRow } from '@/components/ui/settings.tsx';
import { UsernameHint } from '@/components/username-hint.tsx';

import { BannerStyleSetting } from './ssh-banner.tsx';
import { SshKeys } from './ssh-keys.tsx';

type PasswordForm = { password: string; confirmation: string };

function SshPort() {
  const { t } = useTranslation();
  const [saved, setSaved] = useState<number>();
  const [port, setPort] = useState<number | null>(null);
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState('');

  useEffect(() => {
    void api.getSSHPort().then(
      (rsp) => {
        if (rsp.code === 0) {
          setSaved(rsp.data.port);
          setPort(rsp.data.port);
        } else {
          setError(rsp.msg);
        }
      },
      () => setError(t('managementPorts.loadFailed'))
    );
  }, [t]);

  async function save() {
    if (port === null) return;
    setBusy(true);
    try {
      const rsp = await api.setSSHPort(port);
      if (rsp.code !== 0) return showRequestError(rsp);
      setSaved(port);
      void message.success(t('managementPorts.saved'));
    } catch (err) {
      showRequestError(err);
    } finally {
      setBusy(false);
    }
  }

  return (
    <SettingRow
      label={t('managementPorts.ssh')}
      htmlFor="ssh-port"
      description={error || undefined}
    >
      <div className="flex items-center gap-2">
        <InputNumber
          id="ssh-port"
          min={1}
          max={65535}
          precision={0}
          value={port}
          disabled={busy || saved === undefined}
          onChange={setPort}
        />
        <Button
          disabled={port === null || port === saved || saved === undefined}
          loading={busy}
          onClick={save}
        >
          {t('managementPorts.apply')}
        </Button>
      </div>
    </SettingRow>
  );
}

export const Ssh = () => {
  const { t } = useTranslation();
  const [form] = Form.useForm<PasswordForm>();
  const [isEnabled, setIsEnabled] = useState(false);
  // SSH runs for repair although it is off: the server did not start at boot.
  const [isRescue, setIsRescue] = useState(false);
  // Root still has a default password: turning SSH on sets a new one first.
  const [passwordRequired, setPasswordRequired] = useState(true);
  const [isLoading, setIsLoading] = useState(false);
  const [passwordOpen, setPasswordOpen] = useState(false);

  useEffect(() => {
    setIsLoading(true);
    api
      .getSSHState()
      .then((rsp) => {
        if (rsp.code !== 0) throw rsp;
        setIsEnabled(!!rsp.data?.enabled);
        setIsRescue(!!rsp.data?.rescue);
        setPasswordRequired(rsp.data?.passwordRequired !== false);
      })
      .catch((err) => showRequestError(err, 'settings.system.ssh.failed'))
      .finally(() => setIsLoading(false));
  }, []);

  async function disable() {
    setIsLoading(true);
    try {
      const rsp = await api.disableSSH();
      if (rsp.code === 0) {
        setIsEnabled(false);
        setIsRescue(false);
      }
    } finally {
      setIsLoading(false);
    }
  }

  async function enable(values?: PasswordForm) {
    if (values?.password.trim().toLowerCase() === 'root') {
      form.setFields([{ name: 'password', errors: [t('settings.system.ssh.rootForbidden')] }]);
      return;
    }
    setIsLoading(true);
    try {
      const rsp = await api.enableSSH(values?.password);
      if (rsp.code !== 0) {
        showRequestError(rsp, 'settings.system.ssh.failed');
        // A service start error alone is no reason to replace the existing password.
        if (!values) {
          const state = await api.getSSHState();
          if (state.code === 0) setPasswordRequired(state.data?.passwordRequired !== false);
        }
        return;
      }
      setIsEnabled(true);
      setIsRescue(false);
      setPasswordRequired(false);
      setPasswordOpen(false);
      form.resetFields();
    } catch (err) {
      showRequestError(err, 'settings.system.ssh.failed');
    } finally {
      setIsLoading(false);
    }
  }

  return (
    <>
      <SettingRow
        label="SSH"
        description={t('settings.system.ssh.description')}
        help={t('settings.system.ssh.tip')}
        htmlFor="system-ssh"
      >
        <Switch
          id="system-ssh"
          aria-describedby="system-ssh-description"
          checked={isEnabled}
          loading={isLoading}
          onChange={(next) => {
            if (!next) void disable();
            else if (passwordRequired) setPasswordOpen(true);
            else void enable();
          }}
        />
      </SettingRow>
      {isRescue && (
        <Alert
          className="mb-4"
          type="warning"
          showIcon
          title={t('settings.system.ssh.rescue')}
          action={
            <Button size="small" loading={isLoading} onClick={() => void disable()}>
              {t('settings.system.ssh.rescueStop')}
            </Button>
          }
        />
      )}
      <SshPort />
      <SshKeys />
      {isEnabled && <BannerStyleSetting />}
      <Modal
        open={passwordOpen}
        title={t('settings.system.ssh.passwordTitle')}
        footer={null}
        destroyOnHidden
        onCancel={() => {
          if (!isLoading) {
            setPasswordOpen(false);
            form.resetFields();
          }
        }}
      >
        <p className="text-fg-muted mb-5 text-sm">{t('settings.system.ssh.passwordDescription')}</p>
        <Form form={form} layout="vertical" onFinish={enable}>
          <UsernameHint username="root" />
          <Form.Item
            name="password"
            label={t('settings.system.ssh.password')}
            rules={[
              { required: true, message: t('auth.noEmptyPassword') },
              { min: 8, max: 72, message: t('auth.passwordLength') },
              {
                validator: (_, value) =>
                  value?.trim().toLowerCase() === 'root'
                    ? Promise.reject(new Error(t('settings.system.ssh.rootForbidden')))
                    : Promise.resolve()
              }
            ]}
          >
            <Input.Password autoComplete="new-password" />
          </Form.Item>
          <Form.Item
            name="confirmation"
            label={t('settings.system.ssh.confirmation')}
            dependencies={['password']}
            rules={[
              { required: true, message: t('auth.noEmptyPassword') },
              ({ getFieldValue }) => ({
                validator: (_, value) =>
                  !value || getFieldValue('password') === value
                    ? Promise.resolve()
                    : Promise.reject(new Error(t('auth.differentPassword')))
              })
            ]}
          >
            <Input.Password autoComplete="new-password" />
          </Form.Item>
          <div className="flex justify-end gap-2">
            <Button disabled={isLoading} onClick={() => setPasswordOpen(false)}>
              {t('auth.cancel')}
            </Button>
            <Button type="primary" htmlType="submit" loading={isLoading}>
              {t('settings.system.ssh.enable')}
            </Button>
          </div>
        </Form>
      </Modal>
    </>
  );
};
