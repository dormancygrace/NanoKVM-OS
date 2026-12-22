import { Alert, InputNumber, Select, Switch } from 'antd';
import { useTranslation } from 'react-i18next';

import { hidBackendOwner, serverMessage } from '@/lib/serial-ports.ts';
import { Fold, Panel, SettingRow, StatusBadge } from '@/components/ui/settings.tsx';

import { PortSelect } from '../kvm-switch/port-select';
import type { HidForm } from './hid-form.ts';

// Whether the keyboard and mouse reports go through a CH9329 on a serial port instead of the USB gadget. The
// choice is never made by the server on its own: a CH9329 that does not work is shown as not working.
export const HidBackend = ({ form, disabled }: { form: HidForm; disabled: boolean }) => {
  const { t } = useTranslation();
  const { status, draft, error, set } = form;
  const busy = form.busy || disabled;

  if (form.loadFailed && !status) {
    return <Alert type="error" showIcon message={t('settings.hidBackend.loadFailed')} />;
  }
  if (!status || !draft) return null;

  const chip = draft.backend === 'ch9329';
  const inUse = status.backend === 'ch9329';
  const stateTone =
    status.state === 'ready' ? 'success' : status.state === 'offline' ? 'danger' : 'warning';
  const caps = status.capabilities;
  // the server gives the buttons as a mask, one bit for each
  const buttons = caps.mouseButtons.toString(2).replace(/0/g, '').length;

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
              ports={status.ports ?? []}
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
            caps.relativeMouse && t('settings.hidBackend.cap.relative'),
            caps.absoluteMouse && t('settings.hidBackend.cap.absolute'),
            buttons > 0 && t('settings.hidBackend.cap.buttons', { count: buttons }),
            caps.wheel && t('settings.hidBackend.cap.wheel'),
            caps.horizontalWheel && t('settings.hidBackend.cap.pan'),
            caps.keyboardLeds && t('settings.hidBackend.cap.leds')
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
      {error && <Alert type="error" showIcon message={serverMessage(t, error)} />}
      {!error && status.lastError && inUse && (
        <Alert type="warning" showIcon message={status.lastError} />
      )}
    </Panel>
  );
};
