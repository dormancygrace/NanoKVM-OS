import { useEffect, useRef, useState } from 'react';
import { Alert, Button, InputNumber, message, Select, Switch } from 'antd';
import { useTranslation } from 'react-i18next';

import { setKvmSwitch } from '@/api/kvm-switch.ts';
import type { KvmSwitchStatus } from '@/api/kvm-switch.ts';
import { channelCounts, shownChannel, useKvmSwitch } from '@/lib/kvm-switch.ts';
import { kvmSwitchOwner } from '@/lib/serial-ports.ts';
import { confirmAction } from '@/components/ui/confirm.ts';
import { Fold, Panel, SettingRow, StatusBadge } from '@/components/ui/settings.tsx';

import { HidBackend } from './hid-backend';
import { PortSelect } from './port-select';

const bauds = [9600, 19200, 38400, 57600, 115200];

type Draft = {
  enabled: boolean;
  channels: number;
  device: string;
  variant: number;
  baud: number;
  confirmTimeoutMs: number;
};

const draftOf = (s: KvmSwitchStatus): Draft => ({
  enabled: s.enabled,
  channels: s.channels,
  device: s.device,
  variant: s.variant,
  baud: s.baud,
  confirmTimeoutMs: s.confirmTimeoutMs
});

const sameDraft = (a: Draft, b: Draft) => JSON.stringify(a) === JSON.stringify(b);

// Settings > KVM switch > Connection: the switch on its serial port, and the CH9329 that carries the input
// to whichever computer the switch connects.
export const KvmSwitchConnection = () => (
  <div className="space-y-4">
    <SwitchPort />
    <HidBackend />
  </div>
);

const SwitchPort = () => {
  const { t } = useTranslation();
  const { status, load, adopt } = useKvmSwitch();
  const [draft, setDraft] = useState<Draft>();
  const [busy, setBusy] = useState(false);
  const [checking, setChecking] = useState(false);
  const [error, setError] = useState('');
  const [loadFailed, setLoadFailed] = useState(false);
  const editing = useRef(false);

  // What the server says replaces the form unless it is being edited.
  useEffect(() => {
    if (status && !editing.current) setDraft(draftOf(status));
  }, [status]);

  useEffect(() => {
    void load().then((ok) => setLoadFailed(!ok));
  }, [load]);

  async function save() {
    if (!draft || !status || busy) return;
    if (status.enabled && !draft.enabled) {
      const confirmed = await confirmAction({
        title: t('settings.kvmSwitch.confirmOff'),
        content: t('settings.kvmSwitch.confirmOffDescription'),
        danger: true
      });
      if (!confirmed) return;
    }
    setBusy(true);
    setError('');
    try {
      const rsp = await setKvmSwitch(draft);
      if (rsp.code === 0) {
        editing.current = false;
        adopt(rsp.data);
        setDraft(draftOf(rsp.data));
        message.success(t('settings.kvmSwitch.applied'));
      } else {
        // the server's text says what stands in the way (a port in use, a value out of range)
        setError(rsp.msg || t('settings.kvmSwitch.failed'));
      }
    } catch {
      setError(t('settings.kvmSwitch.failed'));
    } finally {
      setBusy(false);
      // who has which port changed with the setting
      void load();
    }
  }

  if (loadFailed && !status) {
    return <Alert type="error" showIcon message={t('settings.kvmSwitch.loadFailed')} />;
  }
  if (!status || !draft) return null;

  const set = (patch: Partial<Draft>) => {
    editing.current = true;
    setDraft({ ...draft, ...patch });
    setError('');
  };
  const dirty = !sameDraft(draft, draftOf(status));
  const linkTone =
    status.link === 'online' ? 'success' : status.link === 'silent' ? 'warning' : 'danger';
  const channel = shownChannel(status);

  return (
    <Panel className="space-y-4">
      <SettingRow
        label={t('settings.kvmSwitch.enabled')}
        description={t('settings.kvmSwitch.enabledDescription')}
        htmlFor="kvm-switch-enabled"
      >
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
            label={t('settings.kvmSwitch.count')}
            description={t('settings.kvmSwitch.countDescription')}
            htmlFor="kvm-switch-count"
          >
            <Select
              id="kvm-switch-count"
              className="w-24"
              value={draft.channels}
              disabled={busy}
              onChange={(channels: number) => set({ channels })}
              options={channelCounts.map((n) => ({ value: n, label: String(n) }))}
            />
          </SettingRow>
          <SettingRow
            label={t('settings.kvmSwitch.port')}
            description={t('settings.kvmSwitch.portDescription')}
            htmlFor="kvm-switch-port"
          >
            <PortSelect
              id="kvm-switch-port"
              ports={status.ports ?? []}
              value={draft.device}
              owner={kvmSwitchOwner}
              disabled={busy}
              onChange={(device) => set({ device })}
            />
          </SettingRow>
          <SettingRow label={t('settings.kvmSwitch.baud')} htmlFor="kvm-switch-baud">
            <Select
              id="kvm-switch-baud"
              className="w-32"
              value={draft.baud}
              disabled={busy}
              onChange={(baud: number) => set({ baud })}
              options={bauds.map((b) => ({ value: b, label: String(b) }))}
            />
          </SettingRow>
          <SettingRow
            label={t('settings.kvmSwitch.variant')}
            description={t(`settings.kvmSwitch.variantDescription.${draft.variant}`)}
            htmlFor="kvm-switch-variant"
          >
            <Select
              id="kvm-switch-variant"
              className="w-64"
              value={draft.variant}
              disabled={busy}
              onChange={(variant: number) => set({ variant })}
              options={[1, 2, 3].map((v) => ({
                value: v,
                label: t(`settings.kvmSwitch.variantName.${v}`)
              }))}
            />
          </SettingRow>
        </>
      )}
      {status.enabled && (
        <SettingRow
          label={t('settings.kvmSwitch.link')}
          description={
            <span aria-live="polite">
              <StatusBadge tone={linkTone}>
                {status.link === 'online'
                  ? channel
                    ? t('settings.kvmSwitch.linkOnline', { n: channel })
                    : t('settings.kvmSwitch.linkOnlineUnknown')
                  : t(`settings.kvmSwitch.links.${status.link}`, { defaultValue: status.link })}
              </StatusBadge>
            </span>
          }
        >
          <Button
            loading={checking}
            onClick={() => {
              setChecking(true);
              void load().finally(() => setChecking(false));
            }}
          >
            {t('settings.kvmSwitch.check')}
          </Button>
        </SettingRow>
      )}
      {status.enabled && status.lastError && status.link !== 'online' && (
        <Alert type="error" showIcon message={status.lastError} />
      )}
      {status.enabled && !status.confirms && (
        <div className="text-fg-muted text-xs">{t('settings.kvmSwitch.noConfirmation')}</div>
      )}
      {draft.enabled && (
        <Fold title={t('settings.hidBackend.advanced')}>
          <SettingRow label={t('settings.kvmSwitch.confirmTimeout')} htmlFor="kvm-switch-confirm">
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
        </Fold>
      )}
      {error && <Alert type="error" showIcon message={error} />}
      <div className="flex items-center gap-3">
        <Button type="primary" loading={busy} disabled={!dirty} onClick={() => void save()}>
          {t('settings.kvmSwitch.apply')}
        </Button>
        <Button
          disabled={busy || !dirty}
          onClick={() => {
            editing.current = false;
            setDraft(draftOf(status));
            setError('');
          }}
        >
          {t('settings.kvmSwitch.cancel')}
        </Button>
      </div>
    </Panel>
  );
};
