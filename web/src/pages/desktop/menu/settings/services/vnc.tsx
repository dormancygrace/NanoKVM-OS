import { useCallback, useEffect, useState } from 'react';
import { Alert, Button, Input, InputNumber, Popconfirm, Select, Switch } from 'antd';
import { CopyIcon, EyeIcon, EyeOffIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { getVnc, setVnc, type VncChange, type VncSettings } from '@/api/vnc.ts';
import { writeClipboardText } from '@/lib/clipboard.ts';
import { pollWhileVisible } from '@/lib/visible-poll.ts';
import {
  IconButton,
  Panel,
  SettingRow,
  SettingsSection,
  StatusBadge
} from '@/components/ui/settings.tsx';

const layoutLabels: Record<string, string> = {
  en: 'dropdownEnglish',
  'en-GB': 'dropdownEnglishUK',
  de: 'dropdownGerman',
  fr: 'dropdownFrench',
  ru: 'dropdownRussian',
  es: 'dropdownSpanish',
  it: 'dropdownItalian',
  ja: 'dropdownJapanese'
};

// Remote access > VNC: the picture, the keyboard and the mouse for VNC viewers.
export const VncPage = () => {
  const { t, i18n } = useTranslation();
  const tr = (key: string, values: Record<string, string> = {}) =>
    t(`settings.netServices.vnc.${key}`, values);
  const [settings, setSettings] = useState<VncSettings>();
  const [port, setPort] = useState<number | null>(null);
  const [saving, setSaving] = useState(false);
  const [error, setError] = useState('');
  const [shown, setShown] = useState(false);
  const [copied, setCopied] = useState('');

  const read = useCallback(() => {
    getVnc()
      .then((rsp) => {
        if (rsp.code !== 0) return setError(rsp.msg);
        setError('');
        setSettings(rsp.data);
      })
      .catch((err: unknown) => setError(err instanceof Error ? err.message : String(err)));
  }, []);

  useEffect(() => {
    read();
    return pollWhileVisible(read, 5000);
  }, [read]);

  useEffect(() => {
    if (settings) setPort(settings.port);
  }, [settings?.port]); // eslint-disable-line react-hooks/exhaustive-deps

  const save = (change: VncChange) => {
    setSaving(true);
    setVnc(change)
      .then((rsp) => {
        if (rsp.code !== 0) return setError(rsp.msg);
        setError('');
        setSettings(rsp.data);
      })
      .catch((err: unknown) => setError(err instanceof Error ? err.message : String(err)))
      .finally(() => setSaving(false));
  };

  if (!settings) return error ? <Alert type="error" showIcon message={error} /> : null;

  // Two colons: a port. With one, viewers take a small number for a display.
  const address = `${window.location.hostname}::${settings.port}`;
  const copy = (what: string, text: string) => {
    void writeClipboardText(text).then(() => {
      setCopied(what);
      window.setTimeout(() => setCopied(''), 1500);
    });
  };
  const portChanged = port !== null && port !== settings.port;
  const time = new Intl.DateTimeFormat(i18n.language.replace('_', '-').replace(/^cz$/, 'cs'), {
    dateStyle: 'short',
    timeStyle: 'short'
  });

  return (
    <div className="space-y-6">
      <SettingsSection description={tr('description')}>
        <SettingRow label={tr('enable')} description={tr('enableHint')} htmlFor="vnc-enable">
          <Switch
            id="vnc-enable"
            checked={settings.enabled}
            loading={saving}
            onChange={(enabled) => save({ enabled })}
          />
        </SettingRow>
        {settings.enabled && (
          <>
            <SettingRow label={tr('port')} description={tr('portHint')} htmlFor="vnc-port">
              <div className="flex items-center gap-2">
                <InputNumber
                  id="vnc-port"
                  min={1}
                  max={65535}
                  precision={0}
                  value={port}
                  onChange={(value) => setPort(value)}
                  onPressEnter={() => portChanged && port && save({ port })}
                />
                {portChanged && (
                  <Button size="small" loading={saving} onClick={() => port && save({ port })}>
                    {tr('save')}
                  </Button>
                )}
              </div>
            </SettingRow>
            <SettingRow
              label={tr('unencrypted')}
              description={tr('unencryptedHint')}
              htmlFor="vnc-unencrypted"
            >
              <Switch
                id="vnc-unencrypted"
                checked={settings.unencrypted}
                loading={saving}
                onChange={(unencrypted) => save({ unencrypted })}
              />
            </SettingRow>
            <SettingRow label={tr('layout')} description={tr('layoutHint')} htmlFor="vnc-layout">
              <Select
                id="vnc-layout"
                className="w-52"
                value={settings.layout}
                options={settings.layouts.map((value) => ({
                  value,
                  label: layoutLabels[value] ? t(`keyboard.${layoutLabels[value]}`) : value
                }))}
                onChange={(layout) => save({ layout })}
              />
            </SettingRow>
          </>
        )}
      </SettingsSection>

      {error && <Alert type="error" showIcon message={error} />}
      {settings.enabled && settings.error && (
        <Alert type="error" showIcon message={settings.error} />
      )}
      {settings.enabled && settings.problem && (
        <Alert
          type="warning"
          showIcon
          message={tr(`problem.${settings.problem}`, { address: settings.problemAddress })}
        />
      )}

      {settings.enabled && settings.password && (
        <SettingsSection title={tr('connect')}>
          <Panel className="space-y-3">
            <div className="flex items-center gap-1">
              <Input
                readOnly
                addonBefore={tr('address')}
                aria-label={tr('address')}
                value={address}
                className="font-mono"
              />
              <IconButton
                label={tr(copied === 'address' ? 'copied' : 'copyAddress')}
                icon={<CopyIcon size={16} />}
                onClick={() => copy('address', address)}
              />
            </div>
            <div className="flex items-center gap-1">
              <Input
                readOnly
                addonBefore={tr('password')}
                aria-label={tr('password')}
                value={shown ? settings.password : '••••••••'}
                className="font-mono"
              />
              <IconButton
                label={tr(shown ? 'hide' : 'show')}
                icon={shown ? <EyeOffIcon size={16} /> : <EyeIcon size={16} />}
                onClick={() => setShown(!shown)}
              />
              <IconButton
                label={tr(copied === 'password' ? 'copied' : 'copyPassword')}
                icon={<CopyIcon size={16} />}
                onClick={() => copy('password', settings.password)}
              />
            </div>
            <p className="text-fg-muted m-0 text-xs">{tr('connectHint')}</p>
            <Popconfirm
              title={tr('newPasswordConfirm')}
              okText={tr('newPassword')}
              onConfirm={() => save({ newPassword: true })}
            >
              <Button size="small" loading={saving}>
                {tr('newPassword')}
              </Button>
            </Popconfirm>
          </Panel>
        </SettingsSection>
      )}

      {settings.enabled && settings.running && (
        <SettingsSection title={tr('viewers')}>
          <Panel className="space-y-3">
            {settings.viewers.length === 0 && (
              <p className="text-fg-muted m-0 text-sm">{tr('noViewers')}</p>
            )}
            {settings.viewers.map((viewer) => (
              <div
                key={`${viewer.address} ${viewer.since}`}
                className="flex flex-wrap items-center gap-2 text-sm"
              >
                <span className="text-fg-strong font-mono">{viewer.address}</span>
                <span className="text-fg-muted">{time.format(viewer.since * 1000)}</span>
                <StatusBadge tone={viewer.picture ? 'success' : 'warning'}>
                  {viewer.picture
                    ? viewer.picture === 'h264'
                      ? 'H.264'
                      : 'JPEG'
                    : tr('noPicture')}
                </StatusBadge>
                <StatusBadge tone={viewer.control ? 'success' : 'neutral'}>
                  {tr(viewer.control ? 'controls' : 'watches')}
                </StatusBadge>
                {!viewer.encrypted && (
                  <StatusBadge tone="warning">{tr('notEncrypted')}</StatusBadge>
                )}
              </div>
            ))}
            <p className="text-fg-muted m-0 text-xs">{tr('controlHint')}</p>
          </Panel>
        </SettingsSection>
      )}
    </div>
  );
};
