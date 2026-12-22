import { Button, Divider, Segmented, Slider, Switch } from 'antd';
import { Volume2Icon, VolumeXIcon, WebcamIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import type { useUsbAudio } from '@/hooks/useUsbAudio.ts';
import type { useUsbMicrophone } from '@/hooks/useUsbMicrophone.ts';
import type { useUsbWebcam } from '@/hooks/useUsbWebcam.ts';
import { MenuItem } from '@/components/menu-item.tsx';
import { MenuTitle } from '@/components/ui/menu.tsx';

import { WebcamPanel } from './webcam.tsx';

type Audio = ReturnType<typeof useUsbAudio>;
type Camera = {
  webcam: ReturnType<typeof useUsbWebcam>;
  microphone: ReturnType<typeof useUsbMicrophone>;
};

// What the computer plays, heard here.
const AudioPanel = ({ audio }: { audio: Audio }) => {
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
  return (
    <div className="w-64">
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
  );
};

// The sound of the computer and what it is given as a webcam, one button of
// the bar: the sound heard here, and this browser's camera and microphone
// sent to the computer. Each part is there when the device has it.
export const SoundMenu = ({ audio, camera }: { audio: Audio; camera?: Camera }) => {
  const { t } = useTranslation();
  const hasAudio = audio.usb || audio.hasHdmi;
  const hasCamera = !!camera?.webcam.available;
  if (!hasAudio && !hasCamera) return null;
  const sending =
    hasCamera &&
    (camera!.webcam.state.kind === 'streaming' || camera!.microphone.state === 'streaming');
  const heard = audio.playing && audio.volume > 0;
  return (
    <MenuItem
      title={
        hasAudio
          ? hasCamera
            ? `${t('audio.title')}, ${t('webcam.title')}`
            : audio.hasHdmi
              ? 'HDMI / USB'
              : t('audio.title')
          : t('webcam.title')
      }
      icon={
        !hasAudio ? (
          <WebcamIcon size={22} className={sending ? 'text-active' : undefined} />
        ) : (
          <span className="relative flex">
            {heard ? <Volume2Icon size={22} className="text-active" /> : <VolumeXIcon size={22} />}
            {sending && (
              <span
                aria-hidden="true"
                className="bg-active absolute -top-0.5 -right-0.5 size-2 rounded-full"
              />
            )}
          </span>
        )
      }
      content={
        <div>
          {hasAudio && <AudioPanel audio={audio} />}
          {hasAudio && hasCamera && <Divider style={{ margin: '12px 0' }} />}
          {hasCamera && (
            <>
              {hasAudio && <MenuTitle className="mb-2">{t('webcam.title')}</MenuTitle>}
              <WebcamPanel webcam={camera!.webcam} microphone={camera!.microphone} />
            </>
          )}
        </div>
      }
    />
  );
};
