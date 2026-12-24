import { useEffect, useRef, useState } from 'react';
import { Alert, Button, Input, InputNumber, message, Select, Switch } from 'antd';
import { useSetAtom } from 'jotai';
import { useTranslation } from 'react-i18next';

import { confirmKvmChannel, setKvmSwitch } from '@/api/kvm-switch.ts';
import type { KvmSwitchKind, KvmSwitchOutput, KvmSwitchStatus } from '@/api/kvm-switch.ts';
import {
  channelCounts,
  channelOffered,
  channelTitle,
  shownChannel,
  useKvmSwitch
} from '@/lib/kvm-switch.ts';
import { kvmSwitchOwner, serverMessage } from '@/lib/serial-ports.ts';
import { settingsRequestAtom } from '@/jotai/settings.ts';
import { useUsbInput } from '@/hooks/useUsbInput.ts';
import { confirmAction } from '@/components/ui/confirm.ts';
import { Fold, Panel, SettingRow, StatusBadge } from '@/components/ui/settings.tsx';

import { PortSelect } from './port-select';

const bauds = [9600, 19200, 38400, 57600, 115200];

const kinds: KvmSwitchKind[] = ['xh-hk4401', 'tesmart', 'hotkey', 'button'];
// these never say which channel they are on
const isBlind = (kind: KvmSwitchKind) => kind === 'hotkey' || kind === 'button';

type Draft = {
  enabled: boolean;
  kind: KvmSwitchKind;
  address: string;
  addressPort: number;
  keyHoldMs: number;
  keyPauseMs: number;
  buttonNext: boolean;
  buttonOutput: KvmSwitchOutput;
  buttonPressMs: number;
  buttonPauseMs: number;
  trusted: boolean;
  channels: number;
  device: string;
  variant: number;
  baud: number;
  confirmTimeoutMs: number;
};

// The times of each kind, with what the server takes.
type Timing = 'confirmTimeoutMs' | 'keyHoldMs' | 'keyPauseMs' | 'buttonPressMs' | 'buttonPauseMs';
const timings: Record<
  Exclude<KvmSwitchKind, 'tesmart'>,
  { field: Timing; min: number; max: number; step: number }[]
> = {
  'xh-hk4401': [{ field: 'confirmTimeoutMs', min: 200, max: 15000, step: 100 }],
  hotkey: [
    { field: 'keyHoldMs', min: 5, max: 1000, step: 10 },
    { field: 'keyPauseMs', min: 5, max: 2000, step: 10 }
  ],
  button: [
    { field: 'buttonPressMs', min: 20, max: 5000, step: 50 },
    { field: 'buttonPauseMs', min: 20, max: 10000, step: 50 }
  ]
};

const draftOf = (s: KvmSwitchStatus): Draft => ({
  enabled: s.enabled,
  kind: s.kind,
  address: s.address,
  addressPort: s.addressPort,
  keyHoldMs: s.keyHoldMs,
  keyPauseMs: s.keyPauseMs,
  buttonNext: s.buttonNext,
  buttonOutput: s.buttonOutput,
  buttonPressMs: s.buttonPressMs,
  buttonPauseMs: s.buttonPauseMs,
  trusted: s.trusted,
  channels: s.channels,
  device: s.device,
  variant: s.variant,
  baud: s.baud,
  confirmTimeoutMs: s.confirmTimeoutMs
});

const sameDraft = (a: Draft, b: Draft) => JSON.stringify(a) === JSON.stringify(b);

// Settings > Computer > KVM switch > Connection: which switch it is and how it is told a channel. What carries the keyboard and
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

type Form = ReturnType<typeof useSwitchForm>;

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
    adopt,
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

const SwitchPort = ({ form }: { form: Form }) => {
  const { t } = useTranslation();
  const { status, draft, error, set, load, busy } = form;
  const [checking, setChecking] = useState(false);

  if (form.loadFailed && !status) {
    return <Alert type="error" showIcon message={t('settings.kvmSwitch.loadFailed')} />;
  }
  if (!status || !draft) return null;

  const linkTone =
    status.link === 'online' || status.link === 'ready'
      ? 'success'
      : status.link === 'silent'
        ? 'warning'
        : 'danger';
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
            label={t('settings.kvmSwitch.kind')}
            description={t(`settings.kvmSwitch.kindDescription.${draft.kind}`)}
            htmlFor="kvm-switch-kind"
          >
            <Select
              id="kvm-switch-kind"
              className="w-64"
              value={draft.kind}
              disabled={busy}
              onChange={(kind: KvmSwitchKind) =>
                set({
                  kind,
                  channels: channelCounts(kind).includes(draft.channels) ? draft.channels : 4
                })
              }
              options={kinds.map((kind) => ({
                value: kind,
                label: t(`settings.kvmSwitch.kindName.${kind}`)
              }))}
            />
          </SettingRow>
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
              options={channelCounts(draft.kind).map((n) => ({ value: n, label: String(n) }))}
            />
          </SettingRow>
          {draft.kind === 'xh-hk4401' && <SerialFields form={form} />}
          {draft.kind === 'tesmart' && <NetworkFields form={form} />}
          {draft.kind === 'hotkey' && <KeyFields form={form} />}
          {draft.kind === 'button' && <ButtonFields form={form} />}
          {isBlind(draft.kind) && (
            <SettingRow
              label={t('settings.kvmSwitch.trusted')}
              description={t('settings.kvmSwitch.trustedDescription')}
              htmlFor="kvm-switch-trusted"
            >
              <Switch
                id="kvm-switch-trusted"
                checked={draft.trusted}
                disabled={busy}
                onChange={(trusted) => set({ trusted })}
              />
            </SettingRow>
          )}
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
      {status.enabled && status.blind && <ConnectedNow form={form} />}
      {status.enabled && !status.confirms && !status.blind && (
        <div className="text-fg-muted text-xs">{t('settings.kvmSwitch.noConfirmation')}</div>
      )}
      {draft.enabled && draft.kind !== 'tesmart' && (
        <Fold title={t('settings.hidBackend.advanced')}>
          {timings[draft.kind].map(({ field, min, max, step }) => (
            <SettingRow
              key={field}
              label={t(`settings.kvmSwitch.${field.replace(/Ms$/, '')}`)}
              htmlFor={`kvm-switch-${field}`}
            >
              <InputNumber
                id={`kvm-switch-${field}`}
                min={min}
                max={max}
                step={step}
                addonAfter="ms"
                value={draft[field]}
                disabled={busy}
                onChange={(value) => set({ [field]: value ?? draftOf(status)[field] })}
              />
            </SettingRow>
          ))}
        </Fold>
      )}
      {error && <Alert type="error" showIcon message={serverMessage(t, error)} />}
    </Panel>
  );
};

// The serial port of an XH-HK4401.
const SerialFields = ({ form }: { form: Form }) => {
  const { t } = useTranslation();
  const { status, draft, set, busy } = form;
  if (!status || !draft) return null;
  return (
    <>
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
  );
};

// The address of a TESmart.
const NetworkFields = ({ form }: { form: Form }) => {
  const { t } = useTranslation();
  const { draft, set, busy } = form;
  if (!draft) return null;
  return (
    <SettingRow
      label={t('settings.kvmSwitch.address')}
      description={t('settings.kvmSwitch.addressDescription')}
      htmlFor="kvm-switch-address"
    >
      <div className="flex gap-2">
        <Input
          id="kvm-switch-address"
          className="w-40"
          maxLength={15}
          placeholder="192.168.1.10"
          value={draft.address}
          disabled={busy}
          onChange={(e) => set({ address: e.target.value.trim() })}
        />
        <InputNumber
          aria-label={t('settings.kvmSwitch.addressPort')}
          className="w-24"
          min={1}
          max={65535}
          controls={false}
          value={draft.addressPort}
          disabled={busy}
          onChange={(value) => set({ addressPort: value ?? 5000 })}
        />
      </div>
    </SettingRow>
  );
};

// A switch that listens for keys: the sequences themselves are with the channels.
const KeyFields = ({ form }: { form: Form }) => {
  const { t } = useTranslation();
  const { status, draft } = form;
  const openSettings = useSetAtom(settingsRequestAtom);
  if (!status || !draft) return null;
  const missing = Array.from({ length: draft.channels }, (_, i) => i + 1).filter(
    (n) => (status.channelEnabled[n - 1] ?? true) && !status.keys[n - 1]
  );
  return (
    <>
      <SettingRow
        label={t('settings.kvmSwitch.keys.title')}
        description={
          missing.length > 0
            ? t('settings.kvmSwitch.keys.missing', { channels: missing.join(', ') })
            : t('settings.kvmSwitch.keys.set')
        }
      >
        <Button onClick={() => openSettings('kvmswitch-channels')}>
          {t('settings.kvmSwitch.keys.open')}
        </Button>
      </SettingRow>
      <Alert type="info" showIcon message={t('settings.kvmSwitch.keys.wiring')} />
    </>
  );
};

// A switch whose button is pressed through the ATX outputs.
const ButtonFields = ({ form }: { form: Form }) => {
  const { t } = useTranslation();
  const { status, draft, set, busy } = form;
  if (!status || !draft) return null;
  const outputs = status.outputs ?? [];
  const used = draft.buttonNext
    ? [draft.buttonOutput]
    : status.buttonOutputs.filter((output) => output !== '');
  const refused = outputs.find(({ output, refused }) => refused && used.includes(output))?.refused;
  return (
    <>
      <SettingRow
        label={t('settings.kvmSwitch.button.mode')}
        description={t(
          draft.buttonNext
            ? 'settings.kvmSwitch.button.nextDescription'
            : 'settings.kvmSwitch.button.eachDescription'
        )}
        htmlFor="kvm-switch-button-mode"
      >
        <Select
          id="kvm-switch-button-mode"
          className="w-64"
          value={draft.buttonNext}
          disabled={busy}
          onChange={(buttonNext: boolean) => set({ buttonNext })}
          options={[
            { value: true, label: t('settings.kvmSwitch.button.next') },
            { value: false, label: t('settings.kvmSwitch.button.each') }
          ]}
        />
      </SettingRow>
      {draft.buttonNext && (
        <SettingRow
          label={t('settings.kvmSwitch.button.output')}
          description={t('settings.kvmSwitch.button.outputDescription')}
          htmlFor="kvm-switch-button-output"
        >
          <Select
            id="kvm-switch-button-output"
            className="w-64"
            value={draft.buttonOutput}
            disabled={busy}
            onChange={(buttonOutput: KvmSwitchOutput) => set({ buttonOutput })}
            options={(['power', 'reset'] as const).map((output) => ({
              value: output,
              label: t(`settings.kvmSwitch.button.outputs.${output}`)
            }))}
          />
        </SettingRow>
      )}
      {(outputs.length === 0 || refused) && (
        <Alert
          type="warning"
          showIcon
          message={t(
            outputs.length === 0
              ? 'settings.kvmSwitch.button.noOutputs'
              : 'settings.kvmSwitch.button.outputsBusy'
          )}
        />
      )}
    </>
  );
};

// For a switch that never says where it is: a person says which computer is on the screen, when the switch's own
// button was used.
const ConnectedNow = ({ form }: { form: Form }) => {
  const { t } = useTranslation();
  const { status } = form;
  const [saving, setSaving] = useState(false);
  if (!status) return null;

  async function say(channel: number) {
    if (saving || !status) return;
    setSaving(true);
    try {
      const rsp = await confirmKvmChannel(channel, status.inputHeld ? (status.pendingId ?? 0) : 0);
      if (rsp.code === 0) form.adopt(rsp.data);
      else void message.error(rsp.msg || t('settings.kvmSwitch.failed'));
    } catch {
      void message.error(t('settings.kvmSwitch.failed'));
    } finally {
      setSaving(false);
    }
  }

  return (
    <SettingRow
      label={t('settings.kvmSwitch.connectedNow')}
      description={t('settings.kvmSwitch.connectedNowDescription')}
      htmlFor="kvm-switch-connected"
    >
      <Select
        id="kvm-switch-connected"
        className="w-64"
        value={status.target || undefined}
        placeholder={t('settings.kvmSwitch.notKnown')}
        loading={saving}
        disabled={saving || status.switching !== ''}
        onChange={(channel: number) => void say(channel)}
        options={status.names
          .map((_, i) => i + 1)
          .filter((n) => channelOffered(status, n))
          .map((n) => ({ value: n, label: channelTitle(status, n) }))}
      />
    </SettingRow>
  );
};
