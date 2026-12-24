import { Fragment, useEffect, useRef, useState } from 'react';
import { Alert, Button, ColorPicker, Input, message, Select, Switch } from 'antd';
import { useTranslation } from 'react-i18next';

import { setKvmSwitch } from '@/api/kvm-switch.ts';
import type { KvmSwitchOutput, KvmSwitchSettings, KvmSwitchStatus } from '@/api/kvm-switch.ts';
import { keyPresets, presetSequence, pressNames } from '@/lib/kvm-keys.ts';
import {
  channelColor,
  channelColors,
  channelCounts,
  channelHasKey,
  useKvmSwitch
} from '@/lib/kvm-switch.ts';
import { Panel, SettingRow } from '@/components/ui/settings.tsx';

import { KeySequence } from './key-sequence';

// color: "" for the colour that goes with the channel's number
type Channel = {
  name: string;
  enabled: boolean;
  color: string;
  // the key sequence of a switch that is told by keys
  keys: string;
  // the output of the channel's button
  button: KvmSwitchOutput | '';
};
type Draft = { count: number; channels: Channel[] };

// The channels as the server has them, for count channels: one beyond those it has is new, unnamed and on.
const channelsOf = (s: KvmSwitchStatus, count: number): Channel[] =>
  Array.from({ length: count }, (_, i) => ({
    name: s.names[i] ?? '',
    enabled: s.channelEnabled[i] ?? true,
    color: s.colors?.[i] ?? '',
    keys: s.keys[i] ?? '',
    button: s.buttonOutputs[i] ?? ''
  }));

const draftOf = (s: KvmSwitchStatus): Draft => ({
  count: s.channels,
  channels: channelsOf(s, s.channels)
});

// Settings > KVM switch > Channels: how many computers the switch has, and for each its name and whether it
// is offered and the colour of its mark. The key of a channel goes with its number.
export const KvmSwitchChannels = () => {
  const { t } = useTranslation();
  const { status, load, adopt } = useKvmSwitch();
  const [draft, setDraft] = useState<Draft>();
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState('');
  const [loadFailed, setLoadFailed] = useState(false);
  const editing = useRef(false);

  useEffect(() => {
    if (status && !editing.current) setDraft(draftOf(status));
  }, [status]);

  useEffect(() => {
    void load().then((ok) => setLoadFailed(!ok));
  }, [load]);

  async function save() {
    if (!draft || busy) return;
    setBusy(true);
    setError('');
    const settings: KvmSwitchSettings = { channels: draft.count };
    draft.channels.forEach((channel, i) => {
      settings[`name${i + 1}`] = channel.name.trim();
      settings[`enabled${i + 1}`] = channel.enabled;
      settings[`color${i + 1}`] = channel.color;
      settings[`keys${i + 1}`] = channel.keys;
      settings[`button${i + 1}`] = channel.button;
    });
    try {
      const rsp = await setKvmSwitch(settings);
      if (rsp.code === 0) {
        editing.current = false;
        adopt(rsp.data);
        setDraft(draftOf(rsp.data));
        message.success(t('settings.kvmSwitch.applied'));
      } else {
        setError(rsp.msg || t('settings.kvmSwitch.failed'));
      }
    } catch {
      setError(t('settings.kvmSwitch.failed'));
    } finally {
      setBusy(false);
    }
  }

  if (loadFailed && !status) {
    return <Alert type="error" showIcon message={t('settings.kvmSwitch.loadFailed')} />;
  }
  if (!status || !draft) return null;

  const change = (next: Draft) => {
    editing.current = true;
    setDraft(next);
    setError('');
  };
  const setChannel = (index: number, patch: Partial<Channel>) =>
    change({
      ...draft,
      channels: draft.channels.map((channel, i) =>
        i === index ? { ...channel, ...patch } : channel
      )
    });
  const byKeys = status.kind === 'hotkey';
  const byButtons = status.kind === 'button' && !status.buttonNext;
  const dirty = JSON.stringify(draft) !== JSON.stringify(draftOf(status));

  return (
    <div className="space-y-4">
      {!status.enabled && (
        <Alert type="info" showIcon message={t('settings.kvmSwitch.enableFirst')} />
      )}
      <Panel className="space-y-4">
        <SettingRow
          label={t('settings.kvmSwitch.count')}
          description={t(
            status.kind === 'xh-hk4401'
              ? 'settings.kvmSwitch.countChoice'
              : 'settings.kvmSwitch.countDescription'
          )}
          htmlFor="kvm-channels-count"
        >
          <Select
            id="kvm-channels-count"
            className="w-24"
            value={draft.count}
            disabled={busy}
            onChange={(count: number) =>
              change({
                count,
                // what was typed for the channels that stay is kept
                channels: channelsOf(status, count).map(
                  (channel, i) => draft.channels[i] ?? channel
                )
              })
            }
            options={channelCounts(status.kind).map((n) => ({ value: n, label: String(n) }))}
          />
        </SettingRow>
        {byKeys && (
          <SettingRow
            label={t('settings.kvmSwitch.keys.preset')}
            description={t('settings.kvmSwitch.keys.presetDescription')}
            htmlFor="kvm-channels-preset"
          >
            <Select
              id="kvm-channels-preset"
              className="w-64"
              value={null}
              placeholder={t('settings.kvmSwitch.keys.presetChoose')}
              disabled={busy}
              onChange={(preset: string | null) =>
                preset &&
                change({
                  ...draft,
                  channels: draft.channels.map((channel, i) => ({
                    ...channel,
                    keys: presetSequence(preset, i + 1)
                  }))
                })
              }
              options={keyPresets.map((preset) => ({
                value: preset,
                label: pressNames(presetSequence(preset, 1)).join('  ')
              }))}
            />
          </SettingRow>
        )}
      </Panel>
      <Panel className="space-y-3">
        <table className="w-full border-collapse text-sm">
          <thead>
            <tr className="text-fg-muted text-left text-xs">
              <th className="w-8 pb-2 font-normal">{t('settings.kvmSwitch.number')}</th>
              <th className="w-10 pb-2" aria-hidden="true" />
              <th className="pb-2 font-normal">{t('settings.kvmSwitch.name')}</th>
              {byButtons && (
                <th className="w-36 pb-2 pl-3 font-normal">
                  {t('settings.kvmSwitch.button.output')}
                </th>
              )}
              <th className="w-24 pb-2 pl-3 font-normal">{t('settings.kvmSwitch.hotkey')}</th>
              <th className="w-14 pb-2 pl-3 font-normal">{t('settings.kvmSwitch.on')}</th>
            </tr>
          </thead>
          <tbody>
            {draft.channels.map((channel, i) => {
              const n = i + 1;
              const label = t('settings.kvmSwitch.channel', { n });
              return (
                <Fragment key={n}>
                  <tr className="border-line border-t">
                    <td className="text-fg-muted py-2 font-medium">{n}</td>
                    <td className="py-2">
                      <ColorPicker
                        size="small"
                        disabledAlpha
                        disabled={busy}
                        value={channel.color || channelColor(n)}
                        presets={[
                          { label: t('settings.kvmSwitch.colorDefault'), colors: channelColors }
                        ]}
                        onChangeComplete={(color) => {
                          const hex = color.toHexString().slice(0, 7).toLowerCase();
                          // the colour of the number is kept as "none chosen", so that it follows the default
                          setChannel(i, { color: hex === channelColor(n) ? '' : hex });
                        }}
                      >
                        <button
                          type="button"
                          aria-label={t('settings.kvmSwitch.color', { n })}
                          title={t('settings.kvmSwitch.color', { n })}
                          disabled={busy}
                          className="nanokvm-button-base border-line block size-5 cursor-pointer rounded-full border-2"
                          style={{ background: channel.color || channelColor(n) }}
                        />
                      </ColorPicker>
                    </td>
                    <td className="py-2">
                      <Input
                        aria-label={`${label}: ${t('settings.kvmSwitch.name')}`}
                        maxLength={32}
                        placeholder={label}
                        value={channel.name}
                        disabled={busy}
                        onChange={(e) => setChannel(i, { name: e.target.value })}
                      />
                    </td>
                    {byButtons && (
                      <td className="py-2 pl-3">
                        <Select
                          aria-label={`${label}: ${t('settings.kvmSwitch.button.output')}`}
                          className="w-full"
                          value={channel.button}
                          disabled={busy}
                          onChange={(button: KvmSwitchOutput | '') => setChannel(i, { button })}
                          options={(['', 'power', 'reset'] as const).map((output) => ({
                            value: output,
                            label: t(`settings.kvmSwitch.button.outputs.${output || 'none'}`)
                          }))}
                        />
                      </td>
                    )}
                    <td className="py-2 pl-3">
                      {channelHasKey(n) && (
                        <kbd className="border-line text-fg-muted rounded-control inline-block border px-2 py-1 text-xs whitespace-nowrap">
                          Alt + {n}
                        </kbd>
                      )}
                    </td>
                    <td className="py-2 pl-3">
                      <Switch
                        aria-label={`${label}: ${t('settings.kvmSwitch.on')}`}
                        checked={channel.enabled}
                        disabled={busy}
                        onChange={(enabled) => setChannel(i, { enabled })}
                      />
                    </td>
                  </tr>
                  {byKeys && (
                    <tr>
                      <td colSpan={2} />
                      <td colSpan={3} className="pb-2">
                        <KeySequence
                          label={`${label}: ${t('settings.kvmSwitch.keys.title')}`}
                          value={channel.keys}
                          disabled={busy}
                          onChange={(keys) => setChannel(i, { keys })}
                        />
                      </td>
                    </tr>
                  )}
                </Fragment>
              );
            })}
          </tbody>
        </table>
        <p className="text-fg-muted m-0 text-xs">{t('settings.kvmSwitch.colorNote')}</p>
      </Panel>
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
    </div>
  );
};
