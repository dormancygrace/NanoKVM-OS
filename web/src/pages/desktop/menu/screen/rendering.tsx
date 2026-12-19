import { Select } from 'antd';
import { useAtom, useAtomValue } from 'jotai';
import { useTranslation } from 'react-i18next';

import { videoModeAtom } from '@/jotai/screen';

import { rendererSettingsAtom, rendererStatusAtom } from '../../screen/presentation-state';

export function Rendering() {
  const { t } = useTranslation();
  const [settings, set] = useAtom(rendererSettingsAtom);
  const status = useAtomValue(rendererStatusAtom);
  const mode = useAtomValue(videoModeAtom);
  const names = {
    auto: t('videoSettings.renderAuto'),
    native: t('videoSettings.renderNative'),
    webgl: 'WebGL2',
    webgpu: 'WebGPU',
    canvas: 'Canvas 2D'
  };
  const classic = mode === 'mjpeg' && status?.backend === 'native';
  const nativeUnavailable = mode === 'direct' || (mode === 'mjpeg' && !classic);
  return (
    <div className="grid grid-cols-2 items-center gap-2 px-3 py-2 text-sm">
      <span>{t('videoSettings.renderer')}</span>
      <Select
        aria-label={t('videoSettings.renderer')}
        value={
          classic
            ? 'native'
            : nativeUnavailable && settings.backend === 'native'
              ? 'auto'
              : settings.backend
        }
        disabled={classic}
        onChange={(backend) => set({ ...settings, backend })}
        options={Object.entries(names).map(([value, label]) => ({
          value,
          label,
          disabled:
            value === 'native'
              ? nativeUnavailable
              : value === 'webgpu'
                ? !window.isSecureContext || !navigator.gpu
                : value === 'webgl' && !window.WebGL2RenderingContext
        }))}
      />
      <span>{t('videoSettings.scaling')}</span>
      <Select
        aria-label={t('videoSettings.scaling')}
        value={settings.high ? 'high' : 'standard'}
        disabled={
          classic || (settings.backend === 'native' && mode !== 'direct' && mode !== 'mjpeg')
        }
        onChange={(value) => set({ ...settings, high: value === 'high' })}
        options={[
          { value: 'standard', label: t('videoSettings.renderStandard') },
          { value: 'high', label: t('videoSettings.renderHigh') }
        ]}
      />
      {status && (
        <div className="text-fg-muted col-span-2 text-xs break-words">
          {t('videoSettings.renderActive', { name: names[status.backend] })}
          {status.reason && <div>{status.reason}</div>}
        </div>
      )}
    </div>
  );
}
