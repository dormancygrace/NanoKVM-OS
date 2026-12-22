import { Button, Segmented, Slider, Switch } from 'antd';
import { Volume2Icon, VolumeXIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import type { useUsbAudio } from '@/hooks/useUsbAudio.ts';
import { MenuItem } from '@/components/menu-item.tsx';

export const AudioMenu = ({ audio }: { audio: ReturnType<typeof useUsbAudio> }) => {
  const { t } = useTranslation();
  const {
    available,
    playing,
    wanted,
    blocked,
    busy,
    error,
    receiving,
    volume,
    setVolume,
    playback,
    start,
    stop
  } = audio;
  if (!audio.usb && !audio.hasHdmi) return null;
  return (
    <MenuItem
      title={audio.hasHdmi ? 'HDMI / USB' : t('audio.title')}
      icon={
        playing && volume > 0 ? (
          <Volume2Icon size={22} className="text-active" />
        ) : (
          <VolumeXIcon size={22} />
        )
      }
      content={
        <div className="w-56">
          {(audio.hasHdmi || audio.hdmi) && (
            <Segmented
              block
              className="mb-3"
              value={audio.hdmi ? 'HDMI' : 'USB'}
              options={[
                { label: 'HDMI', disabled: !audio.hasHdmi, value: 'HDMI' },
                { label: 'USB', disabled: !audio.usb, value: 'USB' }
              ]}
              onChange={(value) => audio.selectHdmi(value === 'HDMI')}
            />
          )}
          <div className="flex items-center justify-between gap-4">
            <span>{t('audio.listen')}</span>
            <Switch
              disabled={!available}
              checked={wanted}
              loading={busy}
              onChange={(on) => (on ? void start() : stop())}
              aria-label={t('audio.listen')}
            />
          </div>
          {blocked && (
            <Button className="mt-2" onClick={() => void start()}>
              {t('audio.resume')}
            </Button>
          )}
          <div className="mt-3">
            {t('audio.volume')}: {volume}%
          </div>
          <Slider
            min={0}
            max={100}
            value={volume}
            aria-label={t('audio.volume')}
            onChange={(value) => {
              setVolume(value);
              const active = playback.current;
              if (active)
                active.gain.gain.setTargetAtTime(value / 100, active.context.currentTime, 0.01);
            }}
          />
          {playing && (
            <div role="status" className="text-fg-muted text-xs">
              {t(
                receiving
                  ? 'audio.receiving'
                  : audio.hdmi && audio.hdmiSignal === false
                    ? 'audio.noHdmiSound'
                    : 'audio.waiting'
              )}
            </div>
          )}
          {error && (
            <div role="alert" className="text-warning text-xs">
              {t(`audio.errors.${error}`, { defaultValue: t('audio.failed') })}
            </div>
          )}
        </div>
      }
    />
  );
};
