import { useCallback, useEffect, useState } from 'react';
import { Alert, Button, Checkbox, Input, message, Segmented, Select, Switch } from 'antd';
import { useTranslation } from 'react-i18next';

import * as api from '@/api/network.ts';
import {
  networkTrialDone,
  startNetworkTrial,
  type NetworkTrialResult
} from '@/lib/network-trial.ts';
import { showRequestError } from '@/lib/show-request-error.ts';
import { Panel, SettingRow, SettingsSection } from '@/components/ui/settings.tsx';

// While Wi-Fi is off the radio cannot tell the channels its country allows
// (status.channels): the usual ones without radar detection. The Wi-Fi helper
// chooses another at start when the country does not allow the one saved.
const fallbackChannels: Record<api.WifiBand, number[]> = {
  '2.4': [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13],
  '5': [36, 40, 44, 48]
};

const validPassword = (value: string) =>
  value.length >= 8 && value.length <= 63 && value.trim() === value && /^[\x20-\x7e]*$/.test(value);
const validSubnet = (value: string) =>
  value === '' ||
  (/^(10\.\d{1,3}\.\d{1,3}|172\.(1[6-9]|2\d|3[01])\.\d{1,3}|192\.168\.\d{1,3})$/.test(value) &&
    value.split('.').every((octet) => Number(octet) <= 255));
const ssidBytes = (value: string) => new TextEncoder().encode(value).length;
const dnsList = (value: string) => value.split(/[\s,]+/).filter(Boolean);
const validDns = (value: string) => {
  const servers = dnsList(value);
  return (
    servers.length <= 3 &&
    servers.every(
      (server) =>
        /^\d{1,3}(\.\d{1,3}){3}$/.test(server) &&
        server.split('.').every((octet) => Number(octet) <= 255) &&
        server !== '0.0.0.0'
    )
  );
};
const duration = (seconds: number) => {
  const h = Math.floor(seconds / 3600);
  const m = Math.floor((seconds % 3600) / 60);
  const s = seconds % 60;
  return `${h}:${String(m).padStart(2, '0')}:${String(s).padStart(2, '0')}`;
};

// The administrator's access point: Wi-Fi serves a network of its own
// instead of joining one. Saved on trial, as a change that can cut this
// page off.
export const WifiAccessPoint = ({ onChanged }: { onChanged?: () => void }) => {
  const { t } = useTranslation();
  const tr = (key: string, options?: Record<string, unknown>) =>
    t(`settings.network.wifiAp.${key}`, options ?? {});
  const [status, setStatus] = useState<api.WifiAPStatus>();
  const [form, setForm] = useState<api.WifiAP>();
  const [password, setPassword] = useState('');
  // As typed; undefined until edited.
  const [dnsText, setDnsText] = useState<string>();
  const [saving, setSaving] = useState(false);
  const [error, setError] = useState('');

  const load = useCallback(async () => {
    try {
      const rsp = await api.getWifiAP();
      if (rsp.code !== 0) throw new Error(rsp.msg);
      setStatus(rsp.data);
      setForm((current) => current ?? { ...rsp.data, password: undefined });
      setError('');
    } catch {
      setError(t('settings.network.wifiAp.loadFailed'));
    }
  }, [t]);

  useEffect(() => {
    void load();
  }, [load]);

  // A trial that was not kept brought the previous settings back: show them,
  // not the edits that were rolled back.
  useEffect(() => {
    const done = (event: Event) => {
      if ((event as CustomEvent<NetworkTrialResult>).detail === 'kept') return;
      setForm(undefined);
      setPassword('');
      setDnsText(undefined);
      void load();
    };
    window.addEventListener(networkTrialDone, done);
    return () => window.removeEventListener(networkTrialDone, done);
  }, [load]);

  // Follow the access point coming up and the devices joining it.
  useEffect(() => {
    if (!status?.enabled) return;
    const timer = window.setInterval(() => void load(), 5000);
    return () => window.clearInterval(timer);
  }, [status?.enabled, load]);

  if (!form) return error ? <Alert type="error" showIcon message={error} /> : null;

  const set = (patch: Partial<api.WifiAP>) => setForm({ ...form, ...patch });
  // The channels the country allows now; a saved one it no longer allows
  // shows as automatic, which the Wi-Fi helper already falls back to.
  const channels = status?.channels
    ? (status.channels[form.band] ?? [])
    : fallbackChannels[form.band];
  const channel = form.channel !== 0 && !channels.includes(form.channel) ? 0 : form.channel;
  const bandAllowed = channels.length > 0;
  const ssidValid = ssidBytes(form.ssid) >= 1 && ssidBytes(form.ssid) <= 32;
  const passwordNeeded = !status?.passwordSet;
  const passwordValid = password === '' ? !passwordNeeded : validPassword(password);
  const subnetValid = validSubnet(form.subnet);
  const dns = dnsText ?? (form.dns ?? []).join(', ');
  const dnsValid = validDns(dns);
  // A 5 GHz band the country allows no channel of is saved all the same: the
  // access point runs on 2.4 GHz until a country allows it.
  const valid =
    ssidValid &&
    passwordValid &&
    subnetValid &&
    dnsValid &&
    (!form.enabled || bandAllowed || form.band === '5');
  const fallback =
    (form.band === '5' && !bandAllowed) || (form.band === status?.band && !!status.bandFallback);
  // Internet and DNS servers apply to the running access point without
  // restarting Wi-Fi (the server tells the same apart).
  const restarts =
    !status?.running ||
    !status.enabled ||
    !form.enabled ||
    form.ssid !== status.ssid ||
    form.band !== status.band ||
    channel !== status.channel ||
    form.hidden !== status.hidden ||
    form.subnet !== status.subnet ||
    password !== '';
  // A new router or DNS servers reach the connected devices with their next
  // lease: within 5 minutes (the Wi-Fi helper leases for 10), or when they rejoin.
  const reconnects =
    !restarts &&
    (form.internet !== status.internet ||
      (form.internet && dnsList(dns).join(' ') !== (status.dns ?? []).join(' ')));

  async function save() {
    if (!form || !valid || saving) return;
    setSaving(true);
    try {
      const rsp = await api.setWifiAP({
        ...form,
        channel,
        password: password || undefined,
        dns: dnsList(dns)
      });
      if (rsp.code !== 0) {
        showRequestError(rsp, 'settings.network.wifiAp.saveFailed');
        return;
      }
      // A trial only when the page itself goes over Wi-Fi.
      if (rsp.data?.trial) startNetworkTrial(rsp.data.trial);
      else void message.success(tr('saved'));
      setPassword('');
      await load();
      onChanged?.();
    } catch (err) {
      showRequestError(err, 'settings.network.wifiAp.saveFailed');
    } finally {
      setSaving(false);
    }
  }

  return (
    // The tab names it: no section title.
    <SettingsSection>
      {error && <Alert type="error" showIcon message={error} />}
      <SettingRow
        htmlFor="wifi-ap-enabled"
        label={tr('enable')}
        // On, its state is in the main Wi-Fi row.
        description={
          status?.enabled ? undefined : (
            <div className="space-y-1">
              <div>{tr('description')}</div>
              <div>{tr('enableDescription')}</div>
            </div>
          )
        }
      >
        <Switch
          id="wifi-ap-enabled"
          aria-describedby="wifi-ap-enabled-description"
          checked={form.enabled}
          disabled={saving}
          onChange={(enabled) => set({ enabled })}
        />
      </SettingRow>
      {/* Turned off, only the switch: its settings stay for next time. */}
      {form.enabled && (
        <>
          {status?.running && status.enabled && (
            <div className="space-y-2">
              <div className="text-sm">{tr('stations')}</div>
              {status.stations.length === 0 ? (
                <div className="text-fg-muted text-xs">{tr('noStations')}</div>
              ) : (
                <Panel flush className="divide-line divide-y">
                  {status.stations.map((station) => (
                    <div
                      key={station.mac}
                      className="flex flex-wrap items-center justify-between gap-x-4 gap-y-1 px-4 py-3"
                    >
                      <div className="min-w-0">
                        <div className="text-sm break-all">
                          {station.hostname || station.ip || station.mac}
                        </div>
                        <div className="text-fg-muted text-xs">
                          {[station.hostname && station.ip, station.mac]
                            .filter(Boolean)
                            .join(' · ')}
                        </div>
                      </div>
                      <div className="text-fg-muted text-xs tabular-nums">
                        {[
                          station.signal !== undefined && `${station.signal} dBm`,
                          station.rate && `${station.rate} Mbit/s`,
                          duration(station.connected)
                        ]
                          .filter(Boolean)
                          .join(' · ')}
                      </div>
                    </div>
                  ))}
                </Panel>
              )}
            </div>
          )}
          <SettingRow
            stacked
            htmlFor="wifi-ap-ssid"
            label={tr('ssid')}
            description={ssidValid ? undefined : tr('invalidSsid')}
          >
            <Input
              id="wifi-ap-ssid"
              value={form.ssid}
              status={ssidValid ? undefined : 'error'}
              disabled={saving}
              onChange={(event) => set({ ssid: event.target.value })}
            />
          </SettingRow>
          <SettingRow
            stacked
            htmlFor="wifi-ap-password"
            label={tr('password')}
            description={passwordValid ? tr('passwordHint') : tr('invalidPassword')}
          >
            <Input.Password
              id="wifi-ap-password"
              aria-describedby="wifi-ap-password-description"
              autoComplete="new-password"
              placeholder={status?.passwordSet ? tr('passwordKeep') : undefined}
              value={password}
              status={passwordValid ? undefined : 'error'}
              disabled={saving}
              onChange={(event) => setPassword(event.target.value)}
            />
          </SettingRow>
          <SettingRow label={tr('band')} description={fallback ? tr('bandFallback') : undefined}>
            <Segmented
              value={form.band}
              disabled={saving}
              onChange={(band) => set({ band: band as api.WifiBand, channel: 0 })}
              options={[
                { label: tr('band24'), value: '2.4' },
                { label: tr('band5'), value: '5' }
              ]}
            />
          </SettingRow>
          <SettingRow htmlFor="wifi-ap-channel" label={tr('channel')}>
            <Select
              id="wifi-ap-channel"
              className="min-w-36"
              value={channel}
              disabled={saving || !bandAllowed}
              onChange={(channel) => set({ channel })}
              options={[
                { label: tr('channelAuto'), value: 0 },
                ...channels.map((channel) => ({
                  label: String(channel),
                  value: channel
                }))
              ]}
            />
          </SettingRow>
          <SettingRow label={tr('hidden')} description={tr('hiddenDescription')}>
            <Checkbox
              checked={form.hidden}
              disabled={saving}
              aria-label={tr('hidden')}
              onChange={(event) => set({ hidden: event.target.checked })}
            />
          </SettingRow>
          <SettingRow label={tr('internet')} description={tr('internetDescription')}>
            <Checkbox
              checked={form.internet}
              disabled={saving}
              aria-label={tr('internet')}
              onChange={(event) => set({ internet: event.target.checked })}
            />
          </SettingRow>
          {form.internet && (
            <SettingRow
              stacked
              htmlFor="wifi-ap-dns"
              label={tr('dns')}
              description={dnsValid ? tr('dnsDescription') : tr('invalidDns')}
            >
              <Input
                id="wifi-ap-dns"
                aria-describedby="wifi-ap-dns-description"
                placeholder={
                  status?.deviceDns?.length ? status.deviceDns.join(', ') : '1.1.1.1, 8.8.8.8'
                }
                value={dns}
                status={dnsValid ? undefined : 'error'}
                disabled={saving}
                onChange={(event) => setDnsText(event.target.value)}
              />
            </SettingRow>
          )}
          <SettingRow
            stacked
            htmlFor="wifi-ap-subnet"
            label={tr('subnet')}
            description={subnetValid ? tr('subnetDescription') : tr('invalidSubnet')}
          >
            <Input
              id="wifi-ap-subnet"
              aria-describedby="wifi-ap-subnet-description"
              placeholder={tr('subnetPlaceholder')}
              value={form.subnet}
              status={subnetValid ? undefined : 'error'}
              disabled={saving}
              onChange={(event) => set({ subnet: event.target.value.trim() })}
            />
          </SettingRow>
        </>
      )}
      {restarts && (form.enabled || status?.enabled) && (
        <Alert type="warning" showIcon message={tr('warning')} />
      )}
      {reconnects && <Alert type="info" showIcon message={tr('reconnect')} />}
      {(form.enabled || status?.enabled) && (
        <div>
          <Button type="primary" loading={saving} disabled={!valid} onClick={() => void save()}>
            {tr('save')}
          </Button>
        </div>
      )}
    </SettingsSection>
  );
};
