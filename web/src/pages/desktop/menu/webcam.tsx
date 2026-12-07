import { Select, Switch } from 'antd';
import { WebcamIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import type { useUsbMicrophone } from '@/hooks/useUsbMicrophone.ts';
import type { useUsbWebcam } from '@/hooks/useUsbWebcam.ts';
import type { WebcamFormat } from '@/hooks/webcam-encoder.worker.ts';
import { MenuItem } from '@/components/menu-item.tsx';

// As applications on the computer name the formats.
const formatNames: Record<WebcamFormat, string> = { mjpeg: 'MJPEG', h264: 'H.264', yuyv: 'YUY2' };

// One switch for the camera and its microphone: the computer sees both as one
// webcam, and the browser asks for both permissions at once.
export const WebcamMenu = ({
  webcam,
  microphone
}: {
  webcam: ReturnType<typeof useUsbWebcam>;
  microphone: ReturnType<typeof useUsbMicrophone>;
}) => {
  const { t } = useTranslation();
  const { available, wanted, setWanted, deviceId, setDeviceId, devices, state, error } = webcam;
  if (!available) return null;
  const streaming = state.kind === 'streaming';
  const recording = microphone.state === 'streaming';

  const turn = (on: boolean) => {
    setWanted(on);
    // Asked here, in the click, so the browser shows one prompt for both;
    // the devices themselves open only when the computer uses them.
    if (on && window.isSecureContext && navigator.mediaDevices?.getUserMedia)
      void navigator.mediaDevices.getUserMedia({ video: true, audio: true }).then(
        (stream) => {
          stream.getTracks().forEach((track) => track.stop());
          void webcam.listDevices();
          void microphone.listDevices();
        },
        () => {}
      );
  };

  return (
    <MenuItem
      title={t('webcam.title')}
      icon={
        <WebcamIcon size={22} className={streaming || recording ? 'text-emerald-400' : undefined} />
      }
      content={
        <div className="w-64">
          <div className="flex items-center justify-between gap-4">
            <span>{t('webcam.send')}</span>
            <Switch checked={wanted} onChange={turn} aria-label={t('webcam.send')} />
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
          {microphone.available && (
            <>
              <div className="mt-3">{t('microphone.microphone')}</div>
              <Select
                className="w-full"
                value={microphone.deviceId}
                onChange={microphone.setDeviceId}
                aria-label={t('microphone.microphone')}
                options={[
                  { value: '', label: t('microphone.defaultMicrophone') },
                  ...microphone.devices.map((d, i) => ({
                    value: d.deviceId,
                    label: d.label || t('microphone.microphoneNumber', { number: i + 1 })
                  }))
                ]}
              />
            </>
          )}
          {wanted && (
            <div role="status" className="mt-2 text-xs text-neutral-400">
              <div>
                {streaming
                  ? t('webcam.streaming', {
                      format: formatNames[state.format],
                      width: state.width,
                      height: state.height,
                      fps: state.fps
                    })
                  : t(state.kind === 'idle' ? 'webcam.idle' : 'webcam.connecting')}
              </div>
              {microphone.available && (
                <div>
                  {t(
                    recording
                      ? 'microphone.streaming'
                      : microphone.state === 'idle'
                        ? 'microphone.idle'
                        : 'microphone.connecting'
                  )}
                </div>
              )}
            </div>
          )}
          {(error || microphone.error) && (
            <div role="alert" className="mt-1 text-xs text-amber-400">
              {error && <div>{t(`webcam.errors.${error}`)}</div>}
              {microphone.error && <div>{t(`microphone.errors.${microphone.error}`)}</div>}
            </div>
          )}
          <div className="mt-2 text-xs text-neutral-500">{t('webcam.hint')}</div>
        </div>
      }
    />
  );
};
