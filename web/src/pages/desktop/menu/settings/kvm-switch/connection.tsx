import { useEffect, useRef, useState } from 'react';
import { Alert, Button, InputNumber, message, Select, Switch } from 'antd';
import { useSetAtom } from 'jotai';
import { useTranslation } from 'react-i18next';

import { setKvmSwitch } from '@/api/kvm-switch.ts';
import type { KvmSwitchStatus } from '@/api/kvm-switch.ts';
import { channelCounts, shownChannel, useKvmSwitch } from '@/lib/kvm-switch.ts';
import { kvmSwitchOwner, serverMessage } from '@/lib/serial-ports.ts';
import { settingsRequestAtom } from '@/jotai/settings.ts';
import { useUsbInput } from '@/hooks/useUsbInput.ts';
import { confirmAction } from '@/components/ui/confirm.ts';
import { Fold, Panel, SettingRow, StatusBadge } from '@/components/ui/settings.tsx';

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

// Settings > Computer > KVM switch > Connection: the switch on its serial port. What carries the keyboard and
// the mouse to the computers behind it (usually a CH9329) is set on Keyboard and mouse: it is a way of input
// with or without a switch, so this page only says which one is in use and leads there.
export const KvmSwitchConnection = () => {
  const { t } = useTranslation();
  const port = useSwitchForm();

  async function apply() {
    if ((await port.save()) === 'saved') void message.success(t('settings.kvmSwitch.applied'));
  }

  return (
    <div className="space-y-4">
      <SwitchPort form={port} />
      {port.status && (
        <div className="flex items-center gap-3">
          <Button
            type="primary"
            loading={port.busy}
            disabled={!port.dirty}
            onClick={() => void apply()}
          >
            {t('settings.kvmSwitch.apply')}
          </Button>
          <Button disabled={port.busy || !port.dirty} onClick={port.reset}>
            {t('settings.kvmSwitch.cancel')}
          </Button>
        </div>
      )}
      <InputLink />
    </div>
  );
};

// Which way the input goes now, and the page where it is set.
const InputLink = () => {
  const { t } = useTranslation();
  const input = useUsbInput();
  const openSettings = useSetAtom(settingsRequestAtom);
  return (
    <Panel>
      <SettingRow
        label={t('settings.input.title')}
        description={
          input.backend === 'ch9329'
            ? t('settings.input.viaCh9329')
            : `${t('settings.input.viaGadget')} ${t('settings.kvmSwitch.inputNote')}`
        }
      >
        <Button onClick={() => openSettings('host-input')}>{t('settings.input.open')}</Button>
      </SettingRow>
    </Panel>
  );
};

function useSwitchForm() {
  const { t } = useTranslation();
  const { status, load, adopt } = useKvmSwitch();
  const [draft, setDraft] = useState<Draft>();
  const [busy, setBusy] = useState(false);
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

  const dirty = Boolean(status && draft && !sameDraft(draft, draftOf(status)));

  async function save(): Promise<'saved' | 'cancelled' | 'failed'> {
    if (!draft || !status || busy) return 'failed';
    if (!dirty) return 'saved';
    if (status.enabled && !draft.enabled) {
      const confirmed = await confirmAction({
        title: t('settings.kvmSwitch.confirmOff'),
        content: t('settings.kvmSwitch.confirmOffDescription'),
        danger: true
      });
      if (!confirmed) return 'cancelled';
    }
    setBusy(true);
    setError('');
    try {
      const rsp = await setKvmSwitch(draft);
      if (rsp.code === 0) {
        editing.current = false;
        adopt(rsp.data);
        setDraft(draftOf(rsp.data));
        return 'saved';
      }
      // the server's text says what stands in the way (a port in use, a value out of range)
      setError(rsp.msg || t('settings.kvmSwitch.failed'));
    } catch {
      setError(t('settings.kvmSwitch.failed'));
    } finally {
      setBusy(false);
      // who has which port changed with the setting
      void load();
    }
    return 'failed';
  }

  return {
    status,
    draft,
    busy,
    error,
    loadFailed,
    dirty,
    load,
    save,
    set: (patch: Partial<Draft>) => {
      if (!draft) return;
      editing.current = true;
      setDraft({ ...draft, ...patch });
      setError('');
    },
    reset: () => {
      editing.current = false;
      if (status) setDraft(draftOf(status));
      setError('');
    }
  };
}

const SwitchPort = ({ form }: { form: ReturnType<typeof useSwitchForm> }) => {
  const { t } = useTranslation();
  const { status, draft, error, set, load, busy } = form;
  const [checking, setChecking] = useState(false);

  if (form.loadFailed && !status) {
    return <Alert type="error" showIcon message={t('settings.kvmSwitch.loadFailed')} />;
  }
  if (!status || !draft) return null;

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
      {error && <Alert type="error" showIcon message={serverMessage(t, error)} />}
    </Panel>
  );
};
