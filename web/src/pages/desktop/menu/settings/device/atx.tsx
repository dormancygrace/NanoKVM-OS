import { useEffect, useState } from 'react';
import { Alert, Switch } from 'antd';
import { useSetAtom } from 'jotai';
import { useTranslation } from 'react-i18next';

import * as api from '@/api/vm.ts';
import { isMissingEndpoint } from '@/lib/atx.ts';
import { refreshLiveStatus } from '@/lib/live-status.ts';
import { showRequestError } from '@/lib/show-request-error.ts';
import { atxEnabledAtom, atxLedsAtom, atxLocalChange } from '@/jotai/atx.ts';
import { SettingRow } from '@/components/ui/settings.tsx';

const KEY_FAILED = 'settings.device.atx.failed';

// The host's ATX connection, through the KVM-B board on a Cube or Lite, on the
// card for PCIe, in two parts. Buttons off: no power button on the toolbar,
// and Redfish, IPMI, MCP and the watchdog cannot press. LEDs off: no LED
// monitor, no host power status or power events.
export const Atx = () => {
  const { t } = useTranslation();
  const setAtxEnabled = useSetAtom(atxEnabledAtom);
  const setAtxLeds = useSetAtom(atxLedsAtom);
  const [state, setState] = useState<api.ATXState>();
  const [busy, setBusy] = useState(false);
  const [loadError, setLoadError] = useState(false);
  const [unsupported, setUnsupported] = useState(false);

  useEffect(() => {
    let disposed = false;
    api
      .getATX()
      .then((rsp) => {
        if (disposed) return;
        if (rsp.code !== 0) setLoadError(true);
        else setState(rsp.data);
      })
      .catch((err) => {
        if (disposed) return;
        if (isMissingEndpoint(err)) setUnsupported(true);
        else setLoadError(true);
      });
    return () => {
      disposed = true;
    };
  }, []);

  async function change(part: api.ATXChange) {
    if (!state || busy) return;
    setBusy(true);
    try {
      let rsp = await api.setATX(part);
      if (rsp.code !== 0) {
        showRequestError(rsp, KEY_FAILED);
        // A failed directory sync can leave the new value in place.
        if (rsp.code !== -3) return;
        rsp = await api.getATX();
        if (rsp.code !== 0) return;
      }
      setState({ ...state, enabled: rsp.data.enabled, leds: rsp.data.leds });
      atxLocalChange.at = performance.now();
      setAtxEnabled(rsp.data.enabled);
      setAtxLeds(rsp.data.leds);
      void refreshLiveStatus({ force: true });
    } catch (err) {
      showRequestError(err, KEY_FAILED);
    } finally {
      setBusy(false);
    }
  }

  if (unsupported) return null;

  const unavailable = state && !state.available;
  return (
    <div className="space-y-4">
      {loadError && <Alert type="error" showIcon message={t(KEY_FAILED)} />}
      <SettingRow
        label={t('settings.device.atx.buttons.title')}
        description={
          unavailable
            ? t('settings.device.atx.unavailable')
            : t('settings.device.atx.buttons.description')
        }
        htmlFor="device-atx"
      >
        <Switch
          id="device-atx"
          aria-describedby="device-atx-description"
          checked={!!state?.enabled}
          loading={!state || busy}
          disabled={!state?.available || busy}
          onChange={(enabled) => void change({ enabled })}
        />
      </SettingRow>
      <SettingRow
        label={t('settings.device.atx.leds.title')}
        description={
          unavailable
            ? t('settings.device.atx.unavailable')
            : t('settings.device.atx.leds.description')
        }
        htmlFor="device-atx-leds"
      >
        <Switch
          id="device-atx-leds"
          aria-describedby="device-atx-leds-description"
          checked={!!state?.leds}
          loading={!state || busy}
          disabled={!state?.available || busy}
          onChange={(leds) => void change({ leds })}
        />
      </SettingRow>
    </div>
  );
};
