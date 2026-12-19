import { Select, Switch } from 'antd';
import { useAtom, useAtomValue } from 'jotai';
import { useTranslation } from 'react-i18next';

import {
  accelerationAtom,
  terminalEngineAtom,
  terminalPreferenceAtom,
  terminalStatusAtom
} from '@/jotai/graphics';
import { videoModeAtom } from '@/jotai/screen';
import { SettingRow, SettingsSection } from '@/components/ui/settings';

import { rendererStatusAtom, videoPreferenceAtom } from '../../../screen/presentation-state';

export default function Graphics() {
  const { t } = useTranslation();
  const [enabled, toggle] = useAtom(accelerationAtom);
  const [video, setVideo] = useAtom(videoPreferenceAtom);
  const [engine, setEngine] = useAtom(terminalEngineAtom);
  const [terminal, setTerminal] = useAtom(terminalPreferenceAtom);
  const status = useAtomValue(rendererStatusAtom);
  const consoleStatus = useAtomValue(terminalStatusAtom);
  const mode = useAtomValue(videoModeAtom);
  const classic = mode === 'mjpeg' && status?.backend === 'native';
  const nativeUnavailable = mode === 'direct' || (mode === 'mjpeg' && !classic);
  const names = {
    auto: t('videoSettings.renderAuto'),
    native: t('videoSettings.renderNative'),
    webgl: 'WebGL2',
    webgpu: 'WebGPU',
    canvas: 'Canvas 2D',
    dom: 'DOM'
  };
  // API exposure is a hint. Only the renderer can confirm the context works.
  const available = {
    webgpu: window.isSecureContext && !!navigator.gpu,
    webgl: !!window.WebGL2RenderingContext
  };
  const options = (values: (keyof typeof names)[]) =>
    values.map((value) => ({
      value,
      label: names[value],
      disabled:
        value === 'native'
          ? nativeUnavailable
          : value === 'webgl' || value === 'webgpu'
            ? !available[value]
            : false
    }));
  const active = (current: typeof status | typeof consoleStatus) =>
    current && (
      <span className="break-words">
        {t('videoSettings.renderActive', { name: names[current.backend] })}
        {current.reason && <span className="block">{current.reason}</span>}
      </span>
    );
  return (
    <div className="space-y-6">
      <SettingsSection
        title={t('settings.appearance.browser')}
        description={t('settings.appearance.browserDesc')}
      >
        <SettingRow
          htmlFor="graphics-gpu"
          label={t('settings.appearance.acceleration')}
          description={t('settings.appearance.accelerationHint')}
        >
          <Switch id="graphics-gpu" checked={enabled} onChange={toggle} />
        </SettingRow>
      </SettingsSection>
      <SettingsSection title={t('videoSettings.title')}>
        <SettingRow
          label={t('videoSettings.renderer')}
          htmlFor="graphics-video"
          description={active(status)}
        >
          <Select
            id="graphics-video"
            style={{ width: 180 }}
            value={
              classic
                ? 'native'
                : nativeUnavailable && video.backend === 'native'
                  ? 'auto'
                  : video.backend
            }
            disabled={!enabled || classic}
            onChange={(backend) => setVideo({ ...video, backend })}
            options={options(['auto', 'webgpu', 'webgl', 'canvas', 'native'])}
          />
        </SettingRow>
        <SettingRow label={t('videoSettings.scaling')} htmlFor="graphics-scaling">
          <Select
            id="graphics-scaling"
            style={{ minWidth: 180 }}
            value={video.high ? 'high' : 'standard'}
            disabled={classic || (video.backend === 'native' && !nativeUnavailable)}
            onChange={(value) => setVideo({ ...video, high: value === 'high' })}
            options={[
              { value: 'standard', label: t('videoSettings.renderStandard') },
              { value: 'high', label: t('videoSettings.renderHigh') }
            ]}
          />
        </SettingRow>
      </SettingsSection>
      <SettingsSection title={t('head.terminal')}>
        <SettingRow
          htmlFor="graphics-engine"
          label={t('settings.appearance.terminalEngine')}
          description={t('settings.appearance.engineHint')}
        >
          <Select
            id="graphics-engine"
            style={{ minWidth: 180 }}
            value={engine}
            onChange={setEngine}
            options={[
              { value: 'auto', label: t('videoSettings.renderAuto') },
              { value: 'ghostty', label: 'Ghostty' },
              { value: 'xterm', label: 'xterm.js' }
            ]}
          />
        </SettingRow>
        <SettingRow
          htmlFor="graphics-terminal"
          label={t('videoSettings.renderer')}
          description={active(consoleStatus) || t('settings.appearance.terminalHint')}
        >
          <Select
            id="graphics-terminal"
            style={{ minWidth: 180 }}
            value={terminal}
            disabled={!enabled}
            options={options(['auto', 'webgpu', 'webgl', 'dom']).map((option) =>
              option.value === 'dom' && engine === 'ghostty'
                ? { ...option, label: names.canvas }
                : option.value === 'webgpu'
                  ? { ...option, label: t('settings.appearance.experimentalGpu') }
                  : option
            )}
            onChange={setTerminal}
          />
        </SettingRow>
      </SettingsSection>
      <SettingsSection title={t('settings.appearance.apis')}>
        {(['webgpu', 'webgl'] as const).map((key) => (
          <SettingRow key={key} label={names[key]}>
            <span className="text-fg-muted text-sm">
              {t(
                available[key] ? 'settings.appearance.available' : 'settings.appearance.unavailable'
              )}
            </span>
          </SettingRow>
        ))}
      </SettingsSection>
    </div>
  );
}
