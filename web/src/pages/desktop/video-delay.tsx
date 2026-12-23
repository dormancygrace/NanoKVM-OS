import { useEffect, useState } from 'react';
import clsx from 'clsx';
import { useAtomValue } from 'jotai';
import { useTranslation } from 'react-i18next';

import { getStreamTiming } from '@/api/stream.ts';
import { videoDelayShownAtom, videoModeAtom, viewerDelayAtom } from '@/jotai/screen.ts';

import { delayStages, type DeviceTiming } from './screen/delay-meter.ts';

// Where the delay between the computer and this screen comes from: one line per
// stage a picture goes through. Clicks go through it to the computer.
export const VideoDelay = () => {
  const shown = useAtomValue(videoDelayShownAtom);
  const mode = useAtomValue(videoModeAtom);
  return shown && mode !== 'mjpeg' ? <DelayPanel /> : null;
};

const DelayPanel = () => {
  const { t, i18n } = useTranslation();
  const viewer = useAtomValue(viewerDelayAtom);
  const [device, setDevice] = useState<DeviceTiming | null>(null);

  useEffect(() => {
    let active = true;
    let timer: ReturnType<typeof setTimeout> | undefined;
    const poll = async () => {
      try {
        if (document.visibilityState === 'visible') {
          const rsp = await getStreamTiming();
          if (active) setDevice(rsp.code === 0 && rsp.data.active ? rsp.data : null);
        }
      } catch {
        if (active) setDevice(null);
      }
      if (active) timer = setTimeout(() => void poll(), 1000);
    };
    void poll();
    return () => {
      active = false;
      clearTimeout(timer);
    };
  }, []);

  const number = (value: number, digits: number) =>
    value.toLocaleString(i18n.language === 'cz' ? 'cs' : i18n.language, {
      minimumFractionDigits: digits,
      maximumFractionDigits: digits
    });
  const ms = (value: number | null) =>
    value === null ? '–' : t('screen.delay.ms', { value: number(value, value < 9.95 ? 1 : 0) });

  const { stages, totalMs, slowest, complete } = delayStages(device, viewer);
  const longest = Math.max(1, ...stages.map((s) => s.ms ?? 0));
  const facts = [
    device && t('screen.delay.sent', { value: device.fps }),
    viewer?.fps != null && t('screen.delay.shown', { value: Math.round(viewer.fps) }),
    device && t('videoSettings.measuredBitrate', { value: number(device.kbps / 1000, 1) }),
    viewer?.rttMs != null && t('screen.delay.rtt', { value: ms(viewer.rttMs) }),
    viewer?.lossPercent != null && t('screen.delay.loss', { value: number(viewer.lossPercent, 1) })
  ].filter(Boolean);

  return (
    <div
      id="video-delay"
      className="pointer-events-none absolute bottom-2 left-2 z-10 w-72 max-w-[calc(100%-1rem)] rounded-lg bg-black/75 px-3 py-2 text-xs text-white"
    >
      <dl className="m-0 grid grid-cols-[auto_1fr_auto] items-center gap-x-2 gap-y-0.5 tabular-nums">
        {stages.map(({ stage, ms: value }) => (
          <div key={stage} className="contents">
            <dt className="text-white/75">{t(`screen.delay.${stage}`)}</dt>
            <span aria-hidden="true" className="h-1.5 rounded-full bg-white/10">
              <span
                className={clsx(
                  'block h-full rounded-full',
                  stage === slowest ? 'bg-amber-400' : 'bg-sky-400'
                )}
                style={{ width: `${((value ?? 0) / longest) * 100}%` }}
              />
            </span>
            <dd className="m-0 text-right">{ms(value)}</dd>
          </div>
        ))}
        <div className="contents font-medium">
          <dt className="col-span-2">
            {t(complete ? 'screen.delay.total' : 'screen.delay.totalPartial')}
          </dt>
          <dd className="m-0 text-right">{ms(totalMs)}</dd>
        </div>
      </dl>
      {facts.length > 0 && <p className="mt-1 mb-0 text-white/75">{facts.join(' · ')}</p>}
    </div>
  );
};
