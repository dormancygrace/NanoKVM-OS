import { useCallback, useEffect, useRef, useState } from 'react';
import { Alert, Button, InputNumber, message, Select } from 'antd';
import { useTranslation } from 'react-i18next';

import { getHidBackend, setHidBackend } from '@/api/hid-backend.ts';
import type { HidBackendName, HidBackendStatus } from '@/api/hid-backend.ts';
import { confirmAction } from '@/components/ui/confirm.ts';
import { Panel, PanelTitle, SettingRow, StatusBadge } from '@/components/ui/settings.tsx';

import { portOptions } from './ports.ts';

const ownerName = 'CH9329 HID backend';

type Draft = {
  backend: HidBackendName;
  device: string;
  baud: number;
  address: number;
  responseTimeoutMs: number;
};

const draftOf = (s: HidBackendStatus): Draft => ({
  backend: s.backend,
  device: s.device,
  baud: s.baud,
  address: s.address,
  responseTimeoutMs: s.responseTimeoutMs
});

const sameDraft = (a: Draft, b: Draft) =>
  a.backend === b.backend &&
  (a.backend === 'gadget' ||
    (a.device === b.device &&
      a.baud === b.baud &&
      a.address === b.address &&
      a.responseTimeoutMs === b.responseTimeoutMs));

// Where the keyboard and mouse reports go: the USB gadget (the default) or a CH9329 on a serial port. The
// choice is never made by the server on its own: a CH9329 that does not work is shown as not working.
export const HidBackend = () => {
  const { t } = useTranslation();
  const [status, setStatus] = useState<HidBackendStatus>();
  const [draft, setDraft] = useState<Draft>();
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState('');
  const [loadFailed, setLoadFailed] = useState(false);
  const editing = useRef(false);

  const load = useCallback(async (adopt: boolean) => {
    try {
      const rsp = await getHidBackend();
      if (rsp.code !== 0) throw new Error(rsp.msg);
      setLoadFailed(false);
      setStatus(rsp.data);
      if (adopt || !editing.current) setDraft(draftOf(rsp.data));
    } catch {
      setLoadFailed(true);
    }
  }, []);

  useEffect(() => {
    void load(true);
    // the state of the chip and who has which port change without this page
    const timer = window.setInterval(() => void load(false), 3000);
    return () => window.clearInterval(timer);
  }, [load]);

  async function apply(force = false) {
    if (!status || !draft || busy) return;
    if (!force && draft.backend !== status.backend) {
      const confirmed = await confirmAction({
        title: t(`settings.usb.hidBackend.confirm.${draft.backend}`),
        content: t('settings.usb.hidBackend.confirmDescription'),
        danger: true
      });
      if (!confirmed) return;
    }
    setBusy(true);
    setError('');
    try {
      const rsp = await setHidBackend({
        backend: draft.backend,
        ...(draft.backend === 'ch9329'
          ? {
              device: draft.device,
              baud: draft.baud,
              address: draft.address,
              responseTimeoutMs: draft.responseTimeoutMs
            }
          : {}),
        force
      });
      if (rsp.code === 0) {
        editing.current = false;
        setStatus(rsp.data);
        setDraft(draftOf(rsp.data));
        message.success(t('settings.usb.hidBackend.applied'));
      } else {
        // the server's text says what stands in the way (a port in use, a key that cannot be released)
        setError(rsp.msg || t('settings.usb.hidBackend.failed'));
        void load(false);
      }
    } catch {
      setError(t('settings.usb.hidBackend.failed'));
      void load(false);
    } finally {
      setBusy(false);
    }
  }

  if (loadFailed && !status) {
    return <Alert type="error" showIcon message={t('settings.usb.hidBackend.loadFailed')} />;
  }
  if (!status || !draft) return null;

  const dirty = !sameDraft(draft, draftOf(status));
  const chip = draft.backend === 'ch9329';
  const options = portOptions(status.ports, draft.device, [ownerName]);
  const stateTone =
    status.state === 'ready' ? 'success' : status.state === 'offline' ? 'danger' : 'warning';
  const caps = status.capabilities;
  const canForce = error.includes('release');
  const set = (patch: Partial<Draft>) => {
    editing.current = true;
    setDraft({ ...draft, ...patch });
    setError('');
  };

  return (
    <Panel className="space-y-4">
      <div className="flex items-center justify-between gap-3">
        <PanelTitle>{t('settings.usb.hidBackend.title')}</PanelTitle>
        <StatusBadge tone={stateTone}>
          {t(`settings.usb.hidBackend.states.${status.state}`, { defaultValue: status.state })}
        </StatusBadge>
      </div>
      <p className="text-fg-muted m-0 text-xs">{t('settings.usb.hidBackend.description')}</p>
      <SettingRow label={t('settings.usb.hidBackend.backend')} htmlFor="hid-backend">
        <Select
          id="hid-backend"
          className="w-56"
          value={draft.backend}
          disabled={busy}
          onChange={(value: HidBackendName) => set({ backend: value })}
          options={[
            { value: 'gadget', label: t('settings.usb.hidBackend.gadget') },
            { value: 'ch9329', label: t('settings.usb.hidBackend.ch9329') }
          ]}
        />
      </SettingRow>
      {chip && (
        <>
          <SettingRow
            label={t('settings.usb.hidBackend.port')}
            description={t('settings.usb.hidBackend.portDescription')}
            htmlFor="hid-backend-port"
          >
            <Select
              id="hid-backend-port"
              className="w-56"
              value={draft.device}
              disabled={busy}
              onChange={(value: string) => set({ device: value })}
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
          <SettingRow label={t('settings.usb.hidBackend.baud')} htmlFor="hid-backend-baud">
            <Select
              id="hid-backend-baud"
              className="w-56"
              value={draft.baud}
              disabled={busy}
              onChange={(value: number) => set({ baud: value })}
              options={status.bauds.map((b) => ({ value: b, label: String(b) }))}
            />
          </SettingRow>
          <SettingRow
            label={t('settings.usb.hidBackend.address')}
            description={t('settings.usb.hidBackend.addressDescription')}
            htmlFor="hid-backend-address"
          >
            <InputNumber
              id="hid-backend-address"
              min={0}
              max={254}
              value={draft.address}
              disabled={busy}
              onChange={(value) => set({ address: value ?? 0 })}
            />
          </SettingRow>
          <SettingRow
            label={t('settings.usb.hidBackend.timeout')}
            description={t('settings.usb.hidBackend.timeoutDescription')}
            htmlFor="hid-backend-timeout"
          >
            <InputNumber
              id="hid-backend-timeout"
              min={20}
              max={5000}
              step={10}
              addonAfter="ms"
              value={draft.responseTimeoutMs}
              disabled={busy}
              onChange={(value) => set({ responseTimeoutMs: value ?? 500 })}
            />
          </SettingRow>
        </>
      )}
      {error && <Alert type="error" showIcon message={error} />}
      {!error && status.lastError && status.backend === 'ch9329' && (
        <Alert type="warning" showIcon message={status.lastError} />
      )}
      <div className="flex items-center gap-3">
        <Button type="primary" loading={busy} disabled={!dirty} onClick={() => void apply()}>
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
        {canForce && (
          <Button danger disabled={busy} onClick={() => void apply(true)}>
            {t('settings.usb.hidBackend.force')}
          </Button>
        )}
      </div>
      <div className="text-fg-muted space-y-1 text-xs">
        <div>
          {t('settings.usb.hidBackend.capabilities')}:{' '}
          {[
            caps.keyboard && t('settings.usb.hidBackend.cap.keyboard'),
            caps.relative && t('settings.usb.hidBackend.cap.relative'),
            caps.absolute && t('settings.usb.hidBackend.cap.absolute'),
            caps.buttons > 0 && t('settings.usb.hidBackend.cap.buttons', { count: caps.buttons }),
            caps.wheel && t('settings.usb.hidBackend.cap.wheel'),
            caps.pan && t('settings.usb.hidBackend.cap.pan'),
            caps.leds && t('settings.usb.hidBackend.cap.leds')
          ]
            .filter(Boolean)
            .join(', ') || '–'}
        </div>
        {status.chip && status.backend === 'ch9329' && (
          <div>
            {t('settings.usb.hidBackend.chip', {
              version: status.chip.version || '–',
              usb: status.chip.usbConnected
                ? t('settings.usb.hidBackend.usbConnected')
                : t('settings.usb.hidBackend.usbNotConnected')
            })}
            {' · '}
            {t('settings.usb.hidBackend.counters', {
              ok: status.chip.acknowledged,
              uncertain: status.chip.uncertain,
              rejected: status.chip.rejected,
              reconnects: status.chip.reconnects
            })}
          </div>
        )}
      </div>
      <SerialPorts ports={status.ports} />
    </Panel>
  );
};

// Who has each serial port. A port is used by one function at a time.
const SerialPorts = ({ ports }: { ports: HidBackendStatus['ports'] }) => {
  const { t } = useTranslation();
  if (!ports.length) return null;
  return (
    <div className="space-y-1">
      <div className="text-fg-muted text-xs font-medium">{t('settings.usb.ports.title')}</div>
      <ul className="m-0 list-none space-y-0.5 p-0 text-xs">
        {ports.map((p) => (
          <li key={p.device} className="flex flex-wrap items-center justify-between gap-2">
            <span className="font-mono">{p.device}</span>
            <span className="text-fg-muted">
              {p.owner
                ? p.hold === 'service'
                  ? t('settings.usb.ports.reservedBy', { owner: p.owner })
                  : t('settings.usb.ports.inUseBy', { owner: p.owner })
                : p.external
                  ? t('settings.usb.ports.external', { owner: p.external })
                  : p.present
                    ? t('settings.usb.ports.free')
                    : t('settings.usb.ports.notPresent')}
            </span>
          </li>
        ))}
      </ul>
    </div>
  );
};
