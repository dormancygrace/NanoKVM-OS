import { useCallback, useEffect, useRef, useState } from 'react';
import { Alert, Button, InputNumber, message, Select, Switch } from 'antd';
import { useTranslation } from 'react-i18next';

import { getHidBackend, setHidBackend } from '@/api/hid-backend.ts';
import type { HidBackendName, HidBackendStatus } from '@/api/hid-backend.ts';
import { hidBackendOwner } from '@/lib/serial-ports.ts';
import { confirmAction } from '@/components/ui/confirm.ts';
import { Fold, Panel, SettingRow, StatusBadge } from '@/components/ui/settings.tsx';

import { PortSelect } from './port-select';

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

// Whether the keyboard and mouse reports go through a CH9329 on a serial port instead of the USB gadget. The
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
        title: t(`settings.hidBackend.confirm.${draft.backend}`),
        content: t('settings.hidBackend.confirmDescription'),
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
        message.success(t('settings.hidBackend.applied'));
      } else {
        // the server's text says what stands in the way (a port in use, a key that cannot be released)
        setError(rsp.msg || t('settings.hidBackend.failed'));
        void load(false);
      }
    } catch {
      setError(t('settings.hidBackend.failed'));
      void load(false);
    } finally {
      setBusy(false);
    }
  }

  if (loadFailed && !status) {
    return <Alert type="error" showIcon message={t('settings.hidBackend.loadFailed')} />;
  }
  if (!status || !draft) return null;

  const dirty = !sameDraft(draft, draftOf(status));
  const chip = draft.backend === 'ch9329';
  const inUse = status.backend === 'ch9329';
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
      <SettingRow
        label={t('settings.hidBackend.title')}
        description={t('settings.hidBackend.description')}
        htmlFor="hid-backend"
      >
        <Switch
          id="hid-backend"
          checked={chip}
          disabled={busy}
          onChange={(on) => set({ backend: on ? 'ch9329' : 'gadget' })}
        />
      </SettingRow>
      {chip && (
        <>
          <SettingRow label={t('settings.hidBackend.port')} htmlFor="hid-backend-port">
            <PortSelect
              id="hid-backend-port"
              ports={status.ports}
              value={draft.device}
              owner={hidBackendOwner}
              disabled={busy}
              onChange={(device) => set({ device })}
            />
          </SettingRow>
          <SettingRow label={t('settings.hidBackend.baud')} htmlFor="hid-backend-baud">
            <Select
              id="hid-backend-baud"
              className="w-32"
              value={draft.baud}
              disabled={busy}
              onChange={(value: number) => set({ baud: value })}
              options={status.bauds.map((b) => ({ value: b, label: String(b) }))}
            />
          </SettingRow>
        </>
      )}
      <div className="space-y-0.5">
        <div className="text-fg">{t('settings.hidBackend.state')}</div>
        <div aria-live="polite">
          {inUse ? (
            <StatusBadge tone={stateTone}>
              {t(`settings.hidBackend.states.${status.state}`, { defaultValue: status.state })}
              {status.chip?.known &&
                `, ${t(
                  status.chip.usbConnected
                    ? 'settings.hidBackend.computerConnected'
                    : 'settings.hidBackend.computerNotConnected'
                )}`}
            </StatusBadge>
          ) : (
            <StatusBadge tone="neutral">{t('settings.hidBackend.gadgetInUse')}</StatusBadge>
          )}
        </div>
        <div className="text-fg-muted text-xs">
          {[
            caps.keyboard && t('settings.hidBackend.cap.keyboard'),
            caps.relative && t('settings.hidBackend.cap.relative'),
            caps.absolute && t('settings.hidBackend.cap.absolute'),
            caps.buttons > 0 && t('settings.hidBackend.cap.buttons', { count: caps.buttons }),
            caps.wheel && t('settings.hidBackend.cap.wheel'),
            caps.pan && t('settings.hidBackend.cap.pan'),
            caps.leds && t('settings.hidBackend.cap.leds')
          ]
            .filter(Boolean)
            .join(', ')}
        </div>
      </div>
      {chip && (
        <Fold title={t('settings.hidBackend.advanced')}>
          <SettingRow
            label={t('settings.hidBackend.address')}
            description={t('settings.hidBackend.addressDescription')}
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
            label={t('settings.hidBackend.timeout')}
            description={t('settings.hidBackend.timeoutDescription')}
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
          {status.chip && inUse && (
            <div className="text-fg-muted text-xs">
              {t('settings.hidBackend.chip', {
                version: status.chip.version || '–',
                usb: status.chip.usbConnected
                  ? t('settings.hidBackend.usbConnected')
                  : t('settings.hidBackend.usbNotConnected')
              })}
              {' · '}
              {t('settings.hidBackend.counters', {
                ok: status.chip.acknowledged,
                uncertain: status.chip.uncertain,
                rejected: status.chip.rejected,
                reconnects: status.chip.reconnects
              })}
            </div>
          )}
        </Fold>
      )}
      {error && <Alert type="error" showIcon message={error} />}
      {!error && status.lastError && inUse && (
        <Alert type="warning" showIcon message={status.lastError} />
      )}
      <div className="flex items-center gap-3">
        <Button type="primary" loading={busy} disabled={!dirty} onClick={() => void apply()}>
          {t('settings.hidBackend.apply')}
        </Button>
        <Button
          disabled={busy || !dirty}
          onClick={() => {
            editing.current = false;
            setDraft(draftOf(status));
            setError('');
          }}
        >
          {t('settings.hidBackend.cancel')}
        </Button>
        {canForce && (
          <Button danger disabled={busy} onClick={() => void apply(true)}>
            {t('settings.hidBackend.force')}
          </Button>
        )}
      </div>
    </Panel>
  );
};
