import { useCallback, useEffect, useRef, useState } from 'react';
import {
  Alert,
  Button,
  Collapse,
  ConfigProvider,
  Form,
  Input,
  InputNumber,
  message,
  Popconfirm,
  Select,
  Spin,
  Switch,
  Typography
} from 'antd';
import { useAtom, useAtomValue } from 'jotai';
import { useTranslation } from 'react-i18next';

import {
  configureRustDesk,
  getRustDeskStatus,
  regenerateRustDeskPassword,
  type RustDeskConfig
} from '@/api/rustdesk';
import { showRequestError } from '@/lib/show-request-error.ts';
import { pollWhileVisible } from '@/lib/visible-poll';
import { rustDeskStatusAtom } from '@/jotai/rustdesk';
import { themeAtom } from '@/jotai/settings.ts';
import { SettingsSection, StatusBadge } from '@/components/ui/settings.tsx';

export const RustDeskControls = ({ onOpenLicenses }: { onOpenLicenses: () => void }) => {
  const { t } = useTranslation('translation', { keyPrefix: 'settings.rustdesk' });
  const [status, setStatus] = useAtom(rustDeskStatusAtom);
  const dark = useAtomValue(themeAtom) === 'dark';
  const [error, setError] = useState('');
  const [busy, setBusy] = useState(false);
  const [form] = Form.useForm<RustDeskConfig>();
  const dirty = useRef(false);
  const mounted = useRef(false);
  const working = useRef(false);
  const pending = useRef(false);
  const generation = useRef(0);
  const statusRequest = useRef<AbortController | null>(null);
  const official = Form.useWatch('use_official_id_server', form);
  const passwordMode = Form.useWatch('password_mode', form);
  const audioEnabled = Form.useWatch('audio_enabled', form);
  const [protocolMajor, protocolMinor] = (status?.rustdesk_version || '0.0').split('.').map(Number);
  const rotatesOnLogin = protocolMajor > 1 || (protocolMajor === 1 && protocolMinor >= 5);
  const refresh = useCallback(async () => {
    if (!mounted.current || working.current || pending.current) return;
    pending.current = true;
    const started = generation.current;
    const controller = new AbortController();
    statusRequest.current = controller;
    try {
      const response = await getRustDeskStatus(controller.signal);
      if (started !== generation.current) return;
      if (response.code !== 0) {
        setError(response.msg);
        return;
      }
      const next = response.data;
      setStatus(next);
      if (!dirty.current)
        form.setFieldsValue({
          audio_enabled: true,
          local_pointer: false,
          ...next.config,
          password: ''
        });
      setError('');
    } catch {
      if (started === generation.current && !controller.signal.aborted) setError(t('failed'));
    } finally {
      if (started === generation.current) pending.current = false;
    }
  }, [form, setStatus, t]);

  useEffect(() => {
    mounted.current = true;
    void refresh();
    const stop = pollWhileVisible(() => void refresh(), 4000);
    const invalidate = () => {
      generation.current++;
      statusRequest.current?.abort();
      pending.current = false;
    };
    return () => {
      mounted.current = false;
      invalidate();
      stop();
    };
  }, [refresh]);

  const operation = async (action: 'regenerate-password' | 'save') => {
    if (!mounted.current || working.current) return;
    const entered = generation.current;
    let values: RustDeskConfig | undefined;
    if (action === 'save') {
      try {
        values = await form.validateFields();
      } catch {
        return;
      }
    }
    if (!mounted.current || entered !== generation.current) return;
    const started = ++generation.current;
    statusRequest.current?.abort();
    pending.current = false;
    working.current = true;
    setBusy(true);
    try {
      const response =
        action === 'save' ? await configureRustDesk(values!) : await regenerateRustDeskPassword();
      if (!mounted.current || started !== generation.current) return;
      if (response.code !== 0) {
        showRequestError(response, 'settings.rustdesk.failed');
        return;
      }
      if (action !== 'regenerate-password') dirty.current = false;
      message.success(action === 'save' ? t('saved') : t('passwordUpdated'));
      setError('');
    } catch (err) {
      if (mounted.current && started === generation.current)
        showRequestError(err, 'settings.rustdesk.failed');
    } finally {
      working.current = false;
      if (mounted.current) {
        setBusy(false);
        if (started === generation.current) await refresh();
      }
    }
  };

  return (
    <div className="min-w-0 space-y-6">
      {error && <Alert type="error" title={error} showIcon />}
      {!status && !error && <Spin />}
      <SettingsSection>
        {status && (
          <div className="text-fg-muted flex flex-col gap-1 text-sm">
            <span>
              {t('packageVersion')}: {status.version || t('unknownVersion')}
            </span>
            <span>
              {t('rustdeskVersion')}: {status.rustdesk_version || t('unknownVersion')}
            </span>
          </div>
        )}
        <div className="flex flex-wrap items-center gap-4">
          {status && (
            <StatusBadge tone={status.running ? 'success' : 'neutral'}>
              {status.running ? t('running') : t('stopped')}
            </StatusBadge>
          )}
          {status?.running && (
            <StatusBadge tone={status.runtime?.registered ? 'success' : 'warning'}>
              {status.runtime?.registered ? t('registered') : t('registering')}
            </StatusBadge>
          )}
        </div>

        {status?.id && (
          <div className="break-all">
            <strong>{t('id')}: </strong>
            <Typography.Text copyable>{status.id}</Typography.Text>
          </div>
        )}
        {status?.config.password_mode === 'temporary' && (
          <div>
            {status.temporary_password ? (
              <div className="flex flex-wrap items-center gap-2">
                <strong>{t('temporaryPassword')}: </strong>
                <Typography.Text code copyable>
                  {status.temporary_password}
                </Typography.Text>
                <Popconfirm
                  title={t('regenerateConfirm')}
                  onConfirm={() => operation('regenerate-password')}
                >
                  <Button disabled={busy || !status.running}>{t('newPassword')}</Button>
                </Popconfirm>
              </div>
            ) : (
              <p>{status.running ? t('waitingForPassword') : t('startForPassword')}</p>
            )}
            <p className="text-fg-muted mt-2 mb-0 text-sm">
              {rotatesOnLogin ? t('rotatingTemporaryHint') : t('temporaryHint')}
            </p>
          </div>
        )}
        <p className="m-0">{t('explain')}</p>
      </SettingsSection>
      {status && (
        <ConfigProvider
          theme={{
            // a step lighter than the dialog; the light theme keeps its own white
            token: dark ? { colorBgContainer: '#262626', colorBorder: '#525252' } : {},
            components: {
              Collapse: { headerPadding: '12px 16px', contentPadding: 16 }
            }
          }}
        >
          <Form
            form={form}
            initialValues={{
              audio_enabled: true,
              local_pointer: false,
              ...status.config,
              password: ''
            }}
            layout="vertical"
            disabled={busy}
            onValuesChange={() => {
              dirty.current = true;
            }}
          >
            <Form.Item
              name="service_enabled"
              label={t('enabled')}
              valuePropName="checked"
              extra={t('inputDefaults')}
            >
              <Switch />
            </Form.Item>
            {status.supports_audio_settings && (
              <Form.Item
                name="audio_enabled"
                label={t('transmitAudio')}
                valuePropName="checked"
                extra={t('audioHint')}
              >
                <Switch />
              </Form.Item>
            )}
            {/* Under the switch, and only with something to add to its own
                hint: the sound is already there, or it has to be set up. */}
            {status.supports_audio &&
              (status.supports_audio_settings
                ? audioEnabled !== false && status.usb_audio_enabled
                : true) && (
                <Alert
                  type="info"
                  title={status.usb_audio_enabled ? t('audioEnabled') : t('audioDisabled')}
                  className="mb-4"
                />
              )}
            {status.supports_pointer_settings && (
              <Form.Item
                name="local_pointer"
                label={t('localPointer')}
                valuePropName="checked"
                extra={t('localPointerHint')}
              >
                <Switch />
              </Form.Item>
            )}
            <Form.Item
              name="listen_address"
              label={t('lanAccess')}
              extra={t('lanAccessHint')}
              valuePropName="checked"
              getValueProps={(value) => ({ checked: !!value && value !== '127.0.0.1' })}
              normalize={(checked) => (checked ? '0.0.0.0' : '127.0.0.1')}
            >
              <Switch />
            </Form.Item>
            <Form.Item name="password_mode" label={t('passwordMode')}>
              <Select
                options={[
                  { value: 'temporary', label: t('temporary') },
                  { value: 'permanent', label: t('permanent') }
                ]}
              />
            </Form.Item>
            {passwordMode === 'permanent' && (
              <Form.Item
                name="password"
                label={t('password')}
                rules={[
                  {
                    validator: async (_, value: string) => {
                      if (
                        form.getFieldValue('password_mode') !== 'permanent' ||
                        (!value && status.has_password)
                      )
                        return;
                      const length = new TextEncoder().encode(value || '').length;
                      if (length < 8 || length > 64) throw new Error(t('passwordRequired'));
                    }
                  }
                ]}
              >
                <Input.Password
                  autoComplete="new-password"
                  placeholder={status.has_password ? t('keepPassword') : ''}
                />
              </Form.Item>
            )}
            <Collapse
              className="mb-4"
              items={[
                {
                  key: 'advanced',
                  label: t('advanced'),
                  forceRender: true,
                  children: (
                    <>
                      <Form.Item
                        name="use_official_id_server"
                        label={t('server')}
                        getValueProps={(value) => ({ value: value ? 'official' : 'custom' })}
                        getValueFromEvent={(value) => value === 'official'}
                      >
                        <Select
                          options={[
                            { value: 'official', label: t('public') },
                            { value: 'custom', label: t('custom') }
                          ]}
                        />
                      </Form.Item>
                      {!official && (
                        <>
                          <Alert type="info" title={t('sameServer')} className="mb-4" />
                          <Form.Item
                            name="rendezvous_server"
                            label={t('idServer')}
                            rules={[{ required: true }]}
                          >
                            <Input placeholder="id.example.com:21116" autoComplete="off" />
                          </Form.Item>
                          <Form.Item name="relay_server" label={t('relay')}>
                            <Input placeholder="relay.example.com:21117" autoComplete="off" />
                          </Form.Item>
                          <Form.Item name="server_key" label={t('key')}>
                            <Input autoComplete="off" />
                          </Form.Item>
                        </>
                      )}
                      {status.supports_transport_settings && (
                        <Form.Item label={t('webrtc')} extra={t('transportHint')}>
                          <Typography.Text>{t('webrtcOn')}</Typography.Text>
                        </Form.Item>
                      )}
                      <Alert type="info" title={t('video')} className="mb-4" />
                      <Form.Item
                        name="max_clients"
                        label={t('clients')}
                        rules={[{ required: true }]}
                        className="mb-0"
                      >
                        <InputNumber min={1} max={8} />
                      </Form.Item>
                    </>
                  )
                }
              ]}
            />
            <Button type="primary" loading={busy} onClick={() => void operation('save')}>
              {t('save')}
            </Button>
          </Form>
        </ConfigProvider>
      )}
      {/* The source of the version this device runs is on the licences page. */}
      <p className="text-fg-muted m-0 text-xs">
        {t('license')}{' '}
        <button
          type="button"
          className="nanokvm-button-base text-info cursor-pointer underline"
          onClick={onOpenLicenses}
        >
          {t('licenses')}
        </button>
      </p>
    </div>
  );
};
