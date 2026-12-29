import { useEffect, useRef, useState } from 'react';
import { Alert, Checkbox, Input, Select, Switch } from 'antd';
import clsx from 'clsx';
import { CheckIcon, MonitorIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import * as api from '@/api/vm.ts';
import { showRequestError } from '@/lib/show-request-error.ts';
import { Panel, SettingRow, SettingsSection } from '@/components/ui/settings.tsx';

import { drawSaver, saverHeight, saverWidth } from './saver-picture.ts';

const pictures: api.LCDSaver['picture'][] = [
  'off',
  'status',
  'clock',
  'clock-stars',
  'logo',
  'stars'
];
const delays = [30, 60, 180, 300, 600, 1800, 3600];
const levels = [70, 50, 30, 20, 10, 5];
const steps = [0, 1, 2];
const marks = [
  'date',
  'address',
  'viewers',
  'hdmi',
  'hdmiOut',
  'usb',
  'keyboard',
  'mouse',
  'atx',
  'sd',
  'ethernet',
  'wifi',
  'bluetooth',
  'internet'
] as const;
// As the device takes it (parts/panel/lcd_saver.hpp).
const pingAddress = /^[\da-z.:][\da-z.:-]{0,252}$/i;

// A screensaver as it looks on the device with its own settings. It moves
// unless the system asks for less motion.
const Preview = ({ picture, own }: { picture: api.LCDSaverPicture; own: api.LCDSaverSettings }) => {
  const { i18n } = useTranslation();
  const canvas = useRef<HTMLCanvasElement>(null);
  const latest = useRef({ own, language: i18n.language });
  const redraw = useRef<() => void>(undefined);

  useEffect(() => {
    const context = canvas.current?.getContext('2d');
    if (!context) return;
    context.setTransform(2, 0, 0, 2, 0, 0);
    const began = performance.now();
    const still = window.matchMedia('(prefers-reduced-motion: reduce)').matches;
    // The clock alone and the status only change with the minute.
    const pause = picture === 'clock' || picture === 'status' ? 1000 : 30;
    let frame = 0;
    let drawn = -Infinity;
    const draw = () => {
      const { own, language } = latest.current;
      drawSaver(context, picture, own, language, still ? 0 : performance.now() - began);
    };
    const tick = (now: number) => {
      if (now - drawn >= pause) {
        drawn = now;
        draw();
      }
      frame = requestAnimationFrame(tick);
    };
    redraw.current = draw;
    draw();
    // The digits need the interface's font.
    void document.fonts.load('600 76px "Inter Variable"').then(draw, () => {});
    if (!still) frame = requestAnimationFrame(tick);
    return () => {
      cancelAnimationFrame(frame);
      redraw.current = undefined;
    };
  }, [picture]);

  useEffect(() => {
    latest.current = { own, language: i18n.language };
    redraw.current?.();
  }, [own, i18n.language]);

  return (
    <canvas
      ref={canvas}
      aria-hidden
      width={saverWidth * 2}
      height={saverHeight * 2}
      className="block w-full"
    />
  );
};

// `sleep` is when the screen turns off, counted from the same moment as the
// screensaver's delay: with no more than that it would never show. Below 0 the
// screen is switched off.
const Gallery = ({ initial, sleep }: { initial: api.LCDSaver; sleep: number }) => {
  const { t } = useTranslation();
  const [saver, setSaver] = useState(initial);
  const [saving, setSaving] = useState(false);
  const [ping, setPing] = useState(initial.ping);
  const { picture, delay } = saver;
  const own: api.LCDSaverSettings = picture === 'off' ? {} : saver.pictures[picture];
  const shows = marks.filter((name) => own[name] !== undefined);

  async function save(request: Parameters<typeof api.setLCDSaver>[0], next: api.LCDSaver) {
    if (saving) return;
    setSaving(true);
    try {
      const rsp = await api.setLCDSaver(request);
      if (rsp.code === 0) setSaver(next);
      else showRequestError(rsp, 'settings.device.lcd.failed');
    } catch (err) {
      showRequestError(err, 'settings.device.lcd.failed');
    } finally {
      setSaving(false);
    }
  }

  function choose(value: Partial<Pick<api.LCDSaver, 'picture' | 'delay' | 'ping'>>) {
    const chosen = { picture, delay, ...value };
    void save(chosen, { ...saver, ...chosen });
  }

  // Changes the settings of the picture that is chosen, and only them.
  function change(value: api.LCDSaverSettings) {
    if (picture === 'off') return;
    void save(
      { picture, delay, pictures: { [picture]: value } },
      { ...saver, pictures: { ...saver.pictures, [picture]: { ...own, ...value } } }
    );
  }

  function savePing() {
    const address = ping.trim();
    setPing(address);
    if (pingAddress.test(address) && address !== saver.ping) choose({ ping: address });
  }

  const flag = (name: 'dim' | 'shift' | 'colour', help?: string) =>
    own[name] !== undefined && (
      <SettingRow
        label={t(`settings.device.saver.${name}`)}
        description={help}
        htmlFor={'lcd-saver-' + name}
      >
        <Switch
          id={'lcd-saver-' + name}
          aria-describedby={help && `lcd-saver-${name}-description`}
          checked={own[name]}
          disabled={saving}
          onChange={(value) => change({ [name]: value })}
        />
      </SettingRow>
    );
  const step = (name: 'amount' | 'speed') =>
    own[name] !== undefined && (
      <SettingRow label={t(`settings.device.saver.${name}`)} htmlFor={'lcd-saver-' + name}>
        <Select
          id={'lcd-saver-' + name}
          style={{ width: 180 }}
          value={own[name]}
          disabled={saving}
          options={steps.map((value) => ({
            value,
            label: t(`settings.device.saver.${name}s.${value}`)
          }))}
          onChange={(value) => change({ [name]: value })}
        />
      </SettingRow>
    );

  return (
    <div className="space-y-6">
      <p className="text-fg-muted mt-0 text-sm">{t('settings.device.saver.help')}</p>
      {sleep < 0 && <Alert type="info" showIcon message={t('settings.device.saver.screenOff')} />}
      <div
        role="group"
        aria-label={t('settings.device.saver.title')}
        className="grid grid-cols-2 gap-3 sm:grid-cols-3"
      >
        {pictures.map((value) => {
          const chosen = value === picture;
          return (
            <button
              key={value}
              type="button"
              aria-pressed={chosen}
              aria-disabled={saving}
              className={clsx(
                'nanokvm-button-base rounded-panel cursor-pointer overflow-hidden border-2 border-solid text-left',
                chosen ? 'border-accent' : 'border-line hover:border-fg-muted'
              )}
              onClick={() => !chosen && choose({ picture: value })}
            >
              {value === 'off' ? (
                <span
                  className="text-fg-muted flex w-full items-center justify-center bg-black"
                  style={{ aspectRatio: `${saverWidth} / ${saverHeight}` }}
                >
                  <MonitorIcon size={28} aria-hidden />
                </span>
              ) : (
                <Preview picture={value} own={saver.pictures[value]} />
              )}
              <span className="bg-surface border-line flex items-center justify-between gap-2 border-0 border-t border-solid px-3 py-2">
                <span className={clsx('min-w-0 truncate', chosen && 'text-fg-strong font-medium')}>
                  {t(`settings.device.saver.picture.${value}`)}
                </span>
                {chosen && <CheckIcon size={16} className="text-accent shrink-0" aria-hidden />}
              </span>
            </button>
          );
        })}
      </div>
      {picture !== 'off' && (
        <>
          <SettingRow
            label={t('settings.device.saver.delay')}
            description={
              sleep > 0 && sleep <= delay ? (
                <span className="text-warning">{t('settings.device.saver.late')}</span>
              ) : undefined
            }
            htmlFor="lcd-saver-delay"
          >
            <Select
              id="lcd-saver-delay"
              aria-describedby="lcd-saver-delay-description"
              style={{ width: 180 }}
              value={delay}
              disabled={saving}
              options={delays.map((value) => ({
                value,
                label: t(`settings.device.oled.${value}`)
              }))}
              onChange={(value) => choose({ delay: value })}
            />
          </SettingRow>
          <SettingsSection
            title={t('settings.device.saver.own', {
              picture: t(`settings.device.saver.picture.${picture}`)
            })}
            description={t('settings.device.saver.ownHelp')}
          >
            <Panel className="space-y-4">
              {shows.length > 0 && (
                <SettingRow label={t('settings.device.saver.shows')} stacked>
                  <Checkbox.Group
                    aria-label={t('settings.device.saver.shows')}
                    value={shows.filter((name) => own[name])}
                    disabled={saving}
                    options={shows.map((value) => ({
                      value,
                      label: t(`settings.device.saver.show.${value}`)
                    }))}
                    onChange={(chosen) => {
                      const now: string[] = chosen;
                      change(Object.fromEntries(shows.map((name) => [name, now.includes(name)])));
                    }}
                  />
                </SettingRow>
              )}
              {own.internet && (
                <SettingRow
                  label={t('settings.device.saver.ping')}
                  description={
                    pingAddress.test(ping.trim()) ? (
                      t('settings.device.saver.pingHelp')
                    ) : (
                      <span className="text-danger">{t('settings.device.saver.pingInvalid')}</span>
                    )
                  }
                  htmlFor="lcd-saver-ping"
                >
                  <Input
                    id="lcd-saver-ping"
                    aria-describedby="lcd-saver-ping-description"
                    style={{ width: 180 }}
                    maxLength={253}
                    disabled={saving}
                    value={ping}
                    status={pingAddress.test(ping.trim()) ? undefined : 'error'}
                    onChange={(event) => setPing(event.target.value)}
                    onBlur={savePing}
                    onPressEnter={savePing}
                  />
                </SettingRow>
              )}
              {flag('shift', t('settings.device.saver.shiftHelp'))}
              {step('amount')}
              {step('speed')}
              {flag(
                'colour',
                t(`settings.device.saver.${picture === 'logo' ? 'colourLogo' : 'colourStars'}`)
              )}
              {flag('dim')}
              {own.dim !== false && (
                <SettingRow
                  label={t('settings.device.saver.brightness')}
                  description={t('settings.device.saver.brightnessHelp')}
                  htmlFor="lcd-saver-brightness"
                >
                  <Select
                    id="lcd-saver-brightness"
                    aria-describedby="lcd-saver-brightness-description"
                    style={{ width: 180 }}
                    value={own.brightness}
                    disabled={saving}
                    options={levels.map((value) => ({ value, label: `${value} %` }))}
                    onChange={(brightness) => change({ brightness })}
                  />
                </SettingRow>
              )}
            </Panel>
          </SettingsSection>
        </>
      )}
    </div>
  );
};

// Settings > System > Screensaver: what the device's LCD shows after a while
// without the knob or a finger.
export const Screensaver = () => {
  const { t } = useTranslation();
  const [state, setState] = useState<{ saver: api.LCDSaver; sleep: number }>();
  const [failed, setFailed] = useState(false);

  useEffect(() => {
    let disposed = false;
    api
      .getOLED()
      .then((rsp) => {
        if (disposed) return;
        const saver = rsp.code === 0 ? rsp.data.lcd?.saver : undefined;
        if (saver) setState({ saver, sleep: rsp.data.sleep });
        else setFailed(true);
      })
      .catch(() => {
        if (!disposed) setFailed(true);
      });
    return () => {
      disposed = true;
    };
  }, []);

  if (failed) return <Alert type="error" showIcon message={t('error.requestFailed')} />;
  return state ? <Gallery initial={state.saver} sleep={state.sleep} /> : null;
};
