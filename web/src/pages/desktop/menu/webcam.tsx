import { Select, Switch } from 'antd';
import { WebcamIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import type { useUsbWebcam } from '@/hooks/useUsbWebcam.ts';
import type { WebcamFormat } from '@/hooks/webcam-encoder.worker.ts';
import { MenuItem } from '@/components/menu-item.tsx';

// As applications on the computer name the formats.
const formatNames: Record<WebcamFormat, string> = { mjpeg: 'MJPEG', h264: 'H.264', yuyv: 'YUY2' };

export const WebcamMenu = ({ webcam }: { webcam: ReturnType<typeof useUsbWebcam> }) => {
  const { t } = useTranslation();
  const { available, wanted, setWanted, deviceId, setDeviceId, devices, state, error } = webcam;
  if (!available) return null;
  const streaming = state.kind === 'streaming';
  return (
    <MenuItem
      title={t('webcam.title')}
      icon={<WebcamIcon size={22} className={streaming ? 'text-emerald-400' : undefined} />}
      content={
        <div className="w-64">
          <div className="flex items-center justify-between gap-4">
            <span>{t('webcam.send')}</span>
            <Switch checked={wanted} onChange={setWanted} aria-label={t('webcam.send')} />
          </div>
          <div className="mt-3">{t('webcam.camera')}</div>
          <Select
            className="w-full"
            value={deviceId}
            onChange={setDeviceId}
            aria-label={t('webcam.camera')}
            options={[
              { value: '', label: t('webcam.defaultCamera') },
              ...devices.map((d, i) => ({
                value: d.deviceId,
                label: d.label || t('webcam.cameraNumber', { number: i + 1 })
              }))
            ]}
          />
          {wanted && (
            <div role="status" className="mt-2 text-xs text-neutral-400">
              {streaming
                ? t('webcam.streaming', {
                    format: formatNames[state.format],
                    width: state.width,
                    height: state.height,
                    fps: state.fps
                  })
                : t(state.kind === 'idle' ? 'webcam.idle' : 'webcam.connecting')}
            </div>
          )}
          {error && (
            <div role="alert" className="mt-1 text-xs text-amber-400">
              {t(`webcam.errors.${error}`)}
            </div>
          )}
          <div className="mt-2 text-xs text-neutral-500">{t('webcam.hint')}</div>
        </div>
      }
    />
  );
};
