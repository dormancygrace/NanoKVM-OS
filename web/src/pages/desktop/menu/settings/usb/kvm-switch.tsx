import { useCallback, useEffect, useRef, useState } from 'react';
import { Alert, Button, Input, InputNumber, message, Select, Switch } from 'antd';
import clsx from 'clsx';
import { useTranslation } from 'react-i18next';

import { getKvmSwitch, kvmSwitchEvent, selectKvmChannel, setKvmSwitch } from '@/api/kvm-switch.ts';
import type { KvmSwitchStatus } from '@/api/kvm-switch.ts';
import { client } from '@/lib/websocket.ts';
import { confirmAction } from '@/components/ui/confirm.ts';
import { Panel, PanelTitle, SettingRow, StatusBadge } from '@/components/ui/settings.tsx';

import { portOptions } from './ports.ts';

const ownerName = 'XH-HK4401 switch';
const bauds = [9600, 19200, 38400, 57600, 115200];

type Draft = {
  enabled: boolean;
  device: string;
  variant: number;
  baud: number;
  confirmTimeoutMs: number;
  names: string[];
};

const draftOf = (s: KvmSwitchStatus): Draft => ({
  enabled: s.enabled,
  device: s.device,
  variant: s.variant,
  baud: s.baud,
  confirmTimeoutMs: s.confirmTimeoutMs,
  names: Array.from({ length: s.channels }, (_, i) => s.names[i] ?? '')
});

const sameDraft = (a: Draft, b: Draft) => JSON.stringify(a) === JSON.stringify(b);

const channelLabel = (status: KvmSwitchStatus, channel: number, fallback: string) =>
  status.names[channel - 1] || fallback;

// A four-channel XH-HK4401 switch on a serial port: which computer is connected, switching, and the setting.
// Switching releases every key and button on the computer that is left, so nothing stays pressed on it.
export const KvmSwitch = () => {
  const { t } = useTranslation();
  const [status, setStatus] = useState<KvmSwitchStatus>();
  const [draft, setDraft] = useState<Draft>();
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState('');
  const [loadFailed, setLoadFailed] = useState(false);
  const editing = useRef(false);
  const attempted = useRef(1);

  const adopt = useCallback((next: KvmSwitchStatus) => {
    setStatus((previous) => ({ ports: previous?.ports, ...next }));
    if (!editing.current) setDraft(draftOf(next));
  }, []);

  const load = useCallback(async () => {
    try {
      const rsp = await getKvmSwitch();
      if (rsp.code !== 0) throw new Error(rsp.msg);
      setLoadFailed(false);
      adopt(rsp.data);
    } catch {
      setLoadFailed(true);
    }
  }, [adopt]);

  useEffect(() => {
    void load();
    const timer = window.setInterval(() => void load(), 3000);
    // the server tells every page when the channel or the state changes
    const off = client.on(kvmSwitchEvent, (event: { data: unknown }) => {
      try {
        if (typeof event.data !== 'string') return;
        const envelope = JSON.parse(event.data) as { data?: unknown };
        if (typeof envelope.data !== 'string') return;
        adopt(JSON.parse(envelope.data) as KvmSwitchStatus);
      } catch {
        // not ours
      }
    });
    return () => {
      window.clearInterval(timer);
      off();
    };
  }, [load, adopt]);

  async function choose(channel: number, force = false) {
    if (!status || busy) return;
    attempted.current = channel;
    setBusy(true);
    setError('');
    try {
      const rsp = await selectKvmChannel(channel, force);
      if (rsp.code === 0) {
        adopt(rsp.data);
        const result = rsp.data.result;
        if (result && !result.confirmed && !status.confirms)
          message.info(t('settings.usb.kvmSwitch.notConfirmed'));
        else if (result && !result.usbReady)
          message.warning(t('settings.usb.kvmSwitch.usbNotReady'));
      } else {
        setError(rsp.msg || t('settings.usb.kvmSwitch.failed'));
        void load();
      }
    } catch {
      setError(t('settings.usb.kvmSwitch.failed'));
      void load();
    } finally {
      setBusy(false);
    }
  }

  async function save() {
    if (!draft || !status || busy) return;
    if (status.enabled && !draft.enabled) {
      const confirmed = await confirmAction({
        title: t('settings.usb.kvmSwitch.confirmOff'),
        content: t('settings.usb.kvmSwitch.confirmOffDescription'),
        danger: true
      });
      if (!confirmed) return;
    }
    setBusy(true);
    setError('');
    try {
      const rsp = await setKvmSwitch({
        enabled: draft.enabled,
        device: draft.device,
        variant: draft.variant,
        baud: draft.baud,
        confirmTimeoutMs: draft.confirmTimeoutMs,
        name1: draft.names[0],
        name2: draft.names[1],
        name3: draft.names[2],
        name4: draft.names[3]
      });
      if (rsp.code === 0) {
        editing.current = false;
        adopt(rsp.data);
        setDraft(draftOf(rsp.data));
        message.success(t('settings.usb.kvmSwitch.applied'));
      } else {
        setError(rsp.msg || t('settings.usb.kvmSwitch.failed'));
        void load();
      }
    } catch {
      setError(t('settings.usb.kvmSwitch.failed'));
      void load();
    } finally {
      setBusy(false);
    }
  }

  if (loadFailed && !status) {
    return <Alert type="error" showIcon message={t('settings.usb.kvmSwitch.loadFailed')} />;
  }
  if (!status || !draft) return null;

  const set = (patch: Partial<Draft>) => {
    editing.current = true;
    setDraft({ ...draft, ...patch });
    setError('');
  };
  const dirty = !sameDraft(draft, draftOf(status));
  const working = status.switching !== '';
  const linkTone =
    status.link === 'online' ? 'success' : status.link === 'silent' ? 'warning' : 'danger';
  const options = portOptions(status.ports ?? [], draft.device, [ownerName]);
  const channels = Array.from({ length: status.channels }, (_, i) => i + 1);

  return (
    <Panel className="space-y-4">
      <div className="flex items-center justify-between gap-3">
        <PanelTitle>{t('settings.usb.kvmSwitch.title')}</PanelTitle>
        {status.enabled && (
          <StatusBadge tone={linkTone}>
            {t(`settings.usb.kvmSwitch.links.${status.link}`, { defaultValue: status.link })}
          </StatusBadge>
        )}
      </div>
      <p className="text-fg-muted m-0 text-xs">{t('settings.usb.kvmSwitch.description')}</p>

      {status.enabled && (
        <div className="space-y-2">
          <div className="grid grid-cols-2 gap-2 sm:grid-cols-4">
            {channels.map((channel) => {
              const active = status.channel === channel && status.confirmed;
              const pending = status.requested === channel;
              return (
                <Button
                  key={channel}
                  className={clsx(active && 'border-success!')}
                  type={active ? 'primary' : 'default'}
                  disabled={
                    busy || working || status.link === 'offline' || status.link === 'stopped'
                  }
                  loading={busy && pending}
                  aria-pressed={active}
                  onClick={() => void choose(channel)}
                >
                  {channelLabel(
                    status,
                    channel,
                    t('settings.usb.kvmSwitch.channel', { n: channel })
                  )}
                </Button>
              );
            })}
          </div>
          <div className="text-fg-muted text-xs" aria-live="polite">
            {working
              ? t(`settings.usb.kvmSwitch.phases.${status.switching}`, {
                  defaultValue: status.switching
                })
              : status.channel
                ? status.confirmed
                  ? t('settings.usb.kvmSwitch.active', {
                      name: channelLabel(
                        status,
                        status.channel,
                        t('settings.usb.kvmSwitch.channel', { n: status.channel })
                      )
                    })
                  : t('settings.usb.kvmSwitch.unconfirmed')
                : status.requested
                  ? t('settings.usb.kvmSwitch.requested', { n: status.requested })
                  : t('settings.usb.kvmSwitch.unknown')}
            {status.videoSignal === false && ` · ${t('settings.usb.kvmSwitch.noSignal')}`}
          </div>
          {status.warning && <Alert type="warning" showIcon message={status.warning} />}
          {status.lastError && status.link !== 'online' && (
            <Alert type="error" showIcon message={status.lastError} />
          )}
          {!status.confirms && (
            <div className="text-fg-muted text-xs">
              {t('settings.usb.kvmSwitch.noConfirmation')}
            </div>
          )}
        </div>
      )}

      <SettingRow label={t('settings.usb.kvmSwitch.enabled')} htmlFor="kvm-switch-enabled">
        <Switch
          id="kvm-switch-enabled"
          checked={draft.enabled}
          disabled={busy}
          onChange={(enabled) => set({ enabled })}
        />
      </SettingRow>
      {draft.enabled && (
        <>
          <SettingRow
            label={t('settings.usb.hidBackend.port')}
            description={t('settings.usb.kvmSwitch.portDescription')}
            htmlFor="kvm-switch-port"
          >
            <Select
              id="kvm-switch-port"
              className="w-56"
              value={draft.device}
              disabled={busy}
              onChange={(device: string) => set({ device })}
              options={options.map((o) => ({
                value: o.value,
                disabled: o.disabled,
                label: o.busy
                  ? t('settings.usb.ports.reserved', { device: o.value, owner: o.port.owner })
                  : o.port.present
                    ? o.value
                    : t('settings.usb.ports.absent', { device: o.value })
              }))}
            />
          </SettingRow>
          <SettingRow
            label={t('settings.usb.kvmSwitch.variant')}
            description={t(`settings.usb.kvmSwitch.variantDescription.${draft.variant}`)}
            htmlFor="kvm-switch-variant"
          >
            <Select
              id="kvm-switch-variant"
              className="w-56"
              value={draft.variant}
              disabled={busy}
              onChange={(variant: number) => set({ variant })}
              options={[1, 2, 3].map((v) => ({
                value: v,
                label: t(`settings.usb.kvmSwitch.variantName.${v}`)
              }))}
            />
          </SettingRow>
          <SettingRow label={t('settings.usb.hidBackend.baud')} htmlFor="kvm-switch-baud">
            <Select
              id="kvm-switch-baud"
              className="w-56"
              value={draft.baud}
              disabled={busy}
              onChange={(baud: number) => set({ baud })}
              options={bauds.map((b) => ({ value: b, label: String(b) }))}
            />
          </SettingRow>
          <SettingRow
            label={t('settings.usb.kvmSwitch.confirmTimeout')}
            htmlFor="kvm-switch-confirm"
          >
            <InputNumber
              id="kvm-switch-confirm"
              min={200}
              max={15000}
              step={100}
              addonAfter="ms"
              value={draft.confirmTimeoutMs}
              disabled={busy}
              onChange={(value) => set({ confirmTimeoutMs: value ?? 3000 })}
            />
          </SettingRow>
          {channels.map((channel) => (
            <SettingRow
              key={channel}
              label={t('settings.usb.kvmSwitch.channel', { n: channel })}
              htmlFor={`kvm-switch-name-${channel}`}
            >
              <Input
                id={`kvm-switch-name-${channel}`}
                className="w-56"
                maxLength={32}
                placeholder={t('settings.usb.kvmSwitch.channel', { n: channel })}
                value={draft.names[channel - 1]}
                disabled={busy}
                onChange={(e) =>
                  set({
                    names: draft.names.map((n, i) => (i === channel - 1 ? e.target.value : n))
                  })
                }
              />
            </SettingRow>
          ))}
        </>
      )}
      {error && (
        <Alert
          type="error"
          showIcon
          message={error}
          action={
            error.includes('released') && (
              <Button
                size="small"
                danger
                disabled={busy}
                onClick={() => void choose(attempted.current, true)}
              >
                {t('settings.usb.hidBackend.force')}
              </Button>
            )
          }
        />
      )}
      <div className="flex items-center gap-3">
        <Button type="primary" loading={busy} disabled={!dirty} onClick={() => void save()}>
          {t('settings.usb.apply')}
        </Button>
        <Button
          disabled={busy || !dirty}
          onClick={() => {
            editing.current = false;
            setDraft(draftOf(status));
            setError('');
          }}
        >
          {t('settings.usb.cancel')}
        </Button>
      </div>
    </Panel>
  );
};
