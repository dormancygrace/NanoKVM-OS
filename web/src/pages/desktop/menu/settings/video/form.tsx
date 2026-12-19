import { useEffect, useRef, useState } from 'react';
import { Alert, Button, Collapse, message, Select, Switch } from 'antd';
import { useSetAtom } from 'jotai';
import { useTranslation } from 'react-i18next';

import {
  BITRATE_AUTO,
  BITRATE_CHOICES,
  DEFAULT_ASPECT,
  directCaptureApplies,
  draftChanges,
  draftIssues,
  draftSize,
  effectiveFps,
  h264BlockReason,
  mjpegBlocked,
  monitorAspects,
  monitorTarget,
  QUALITY_CHOICES,
  refreshKept,
  resolutionChoices,
  resolutionOf,
  withResolution,
  type BrowserSupport,
  type DirectCapture,
  type Reason,
  type VideoCapabilities,
  type VideoDraft
} from '@/lib/video-model';
import { videoSmoothingAtom } from '@/jotai/screen';
import { confirmAction } from '@/components/ui/confirm.ts';
import { PanelTitle } from '@/components/ui/settings.tsx';

import { Reset } from '../../screen/reset';
import { applyVideoDraft, setDeviceTransport } from './apply';
import { MonitorIdentityFields } from './monitor-identity';
import { useSyncStreamAtoms } from './use-video-settings';

type Props = {
  caps: VideoCapabilities;
  browser: BrowserSupport;
  saved: VideoDraft;
  directCapture: DirectCapture;
  admin: boolean;
  refresh: () => Promise<void>;
  setIsLocked: (locked: boolean) => void;
};

/*
 * The video settings in two parts. The picture (mode, bitrate, codec) is
 * shared by every viewer and set by administrators; the transport and the
 * player are this browser's own. A mode is the monitor the computer renders
 * and the stream rate, the only choice most users need.
 */
export const VideoForm = ({
  caps,
  browser,
  saved,
  directCapture,
  admin,
  refresh,
  setIsLocked
}: Props) => {
  const { t } = useTranslation();
  const [draft, setDraft] = useState<VideoDraft>(saved);
  const [busy, setBusy] = useState(false);
  const applying = useRef(false);
  const syncAtoms = useSyncStreamAtoms();
  const setVideoSmoothing = useSetAtom(videoSmoothingAtom);

  // Follow device changes made elsewhere while nothing is being edited.
  const savedKey = JSON.stringify(saved);
  const [baseline, setBaseline] = useState(savedKey);
  const dirty = JSON.stringify(draft) !== savedKey;
  useEffect(() => {
    if (savedKey === baseline) return;
    setBaseline(savedKey);
    if (!dirty || applying.current) setDraft(saved);
  }, [savedKey, baseline, dirty, saved]);

  const issues = draftIssues(draft, caps, browser);
  const valid = Object.keys(issues).length === 0;
  const changes = draftChanges(saved, draft, caps);
  // The monitor mode changes, not only its identity.
  const modeRewrite = draftChanges(
    saved,
    { ...draft, identity: saved.identity },
    caps
  ).monitorRewrite;
  const reason = (r?: Reason) => (r ? t(`videoSettings.reason.${r}`) : '');
  const withReason = (label: string, r?: Reason) => (r ? `${label} — ${reason(r)}` : label);
  const hz = (value: number) => t('videoSettings.hz', { value });
  const size = (w: number, h: number) => (w && h ? `${w} × ${h}` : '');
  const mbps = (kbps: number) => t('videoSettings.mbps', { value: kbps / 1000 });

  function change<K extends keyof VideoDraft>(key: K, value: VideoDraft[K]) {
    setDraft((current) => ({ ...current, [key]: value }));
  }

  async function apply(next = draft) {
    if (applying.current) return;
    const nextChanges = draftChanges(saved, next, caps);
    if (nextChanges.keys.length === 0 || Object.keys(draftIssues(next, caps, browser)).length)
      return;
    applying.current = true;
    const ask = (title: string, content: string, okText: string, cancelText?: string) =>
      confirmAction({ title, content, okText, cancelText });
    const powerCycle = admin && nextChanges.monitorRewrite && caps.monitor.requiresPowerCycle;
    if (powerCycle) {
      const confirmed = await ask(
        t('videoSettings.powerCycleTitle'),
        t('videoSettings.powerCycleConfirm'),
        t('videoSettings.powerCycleWrite'),
        t('videoSettings.powerCycleCancel')
      );
      if (!confirmed) {
        applying.current = false;
        return;
      }
    }
    setBusy(true);
    setIsLocked(true);
    try {
      const result = await applyVideoDraft(saved, next, caps, {
        admin,
        confirmPowerCycle: powerCycle
      });
      if (admin) syncAtoms(next, caps);
      if (next.videoSmoothing !== saved.videoSmoothing) setVideoSmoothing(next.videoSmoothing);
      if (next.syncRefresh) setDraft({ ...next, syncRefresh: undefined });
      if (!result.reloading) {
        message.success(
          t(powerCycle ? 'videoSettings.powerCycleWritten' : 'videoSettings.applied')
        );
      }
    } catch (error) {
      message.error(
        error instanceof Error && error.message !== 'video-settings-failed'
          ? error.message
          : t('videoSettings.failed')
      );
    } finally {
      await refresh();
      applying.current = false;
      setBusy(false);
      setIsLocked(false);
    }
  }

  const transportNames = { direct: 'Direct', webrtc: 'WebRTC', mjpeg: 'MJPEG' } as const;
  const deviceTransport = caps.stream.transport;
  // This browser plays another transport than the device's.
  const otherDeviceTransport =
    admin &&
    !!deviceTransport &&
    deviceTransport !== saved.transport &&
    draft.transport === saved.transport;

  async function makeDeviceTransport() {
    if (applying.current) return;
    applying.current = true;
    setBusy(true);
    try {
      await setDeviceTransport(saved.transport);
      message.success(t('videoSettings.applied'));
    } catch (error) {
      message.error(
        error instanceof Error && error.message !== 'video-settings-failed'
          ? error.message
          : t('videoSettings.failed')
      );
    } finally {
      await refresh();
      applying.current = false;
      setBusy(false);
    }
  }

  const row = (label: string, control: React.ReactNode, note?: React.ReactNode) => (
    <div className="grid items-start gap-2 sm:grid-cols-[minmax(0,1fr)_minmax(200px,1.2fr)]">
      <span className="text-fg pt-1 text-sm">{label}</span>
      <div className="flex flex-col gap-1">
        {control}
        {note && <span className="text-fg-muted text-xs leading-relaxed">{note}</span>}
      </div>
    </div>
  );

  const choices = resolutionChoices(caps);
  const current = resolutionOf(draft, caps);
  const choiceOption = (c: (typeof choices)[number]) => {
    return {
      value: c.key,
      label: withReason(size(c.width, c.height), c.available ? undefined : c.reason),
      disabled: !c.available
    };
  };
  // The aspect ratio of the landscape monitor: the current resolution's, 16:9
  // in portrait or for a size no profile matches. Picking another one moves the
  // draft to that ratio's first available size.
  const aspects = monitorAspects(caps);
  const aspect = current?.aspect || DEFAULT_ASPECT;
  const aspectOptions = aspects.map((value) => ({
    value,
    label: value,
    disabled: !choices.some((c) => !c.portrait && c.aspect === value && c.available)
  }));
  const landscape = choices.filter((c) => !c.portrait && (!c.aspect || c.aspect === aspect));
  const portrait = choices.filter((c) => c.portrait);
  const out = draftSize(draft, caps);
  const resolutionOptions = [
    ...(current
      ? []
      : [
          {
            value: 'custom',
            label: t('videoSettings.modeCustom', { value: size(out.width, out.height) }),
            disabled: true
          }
        ]),
    ...(portrait.length
      ? [
          { label: t('videoSettings.landscape'), options: landscape.map(choiceOption) },
          { label: t('videoSettings.portrait'), options: portrait.map(choiceOption) }
        ]
      : landscape.map(choiceOption))
  ];
  // The fastest rate of the resolution: the monitor cannot refresh faster.
  const maxFps = Math.min(caps.stream.maxFps, current?.rates[0] ?? caps.stream.maxFps);
  // Rate-following monitors offer the timings available for this resolution.
  // A saved rate that is not one of them stays selectable, so it is not lost.
  const streamRates = [120, 100, 90, 75, 60, 50, 40, 30];
  const presets = (
    caps.monitor.followsStreamRate && current?.rates.length ? current.rates : streamRates
  ).filter((value) => value >= caps.stream.minFps && value <= maxFps);
  const rateOptions = [
    ...(draft.fps && !presets.includes(draft.fps) ? [draft.fps] : []),
    ...presets
  ].map((value) => ({ value, label: t('videoSettings.fpsValue', { value }) }));
  const target = monitorTarget(draft, caps);
  // Keep an old encoder-only selection distinct from choosing that same
  // number again to program the monitor. No write just for opening Settings.
  const savedMismatch =
    refreshKept(caps) &&
    caps.monitor.followsStreamRate &&
    caps.monitor.refreshHz !== monitorTarget(saved, caps).refresh;
  const legacyRate = savedMismatch && !changes.monitorRewrite && draft.fps === saved.fps;
  if (legacyRate) {
    const rate = caps.monitor.refreshHz
      ? hz(caps.monitor.refreshHz)
      : t('videoSettings.stockProfile');
    rateOptions.unshift({
      value: 0,
      label: t('videoSettings.fpsValue', { value: saved.fps }) + ' · ' + rate
    });
  }
  const delivered = effectiveFps(draft, caps);
  const mjpeg = draft.transport === 'mjpeg';

  return (
    <div className="space-y-6">
      <section className="space-y-3">
        <div>
          <PanelTitle>{t('videoSettings.image')}</PanelTitle>
          <p className="text-fg-muted m-0 text-xs leading-relaxed">
            {t(admin ? 'videoSettings.imageHint' : 'videoSettings.userHint')}
          </p>
        </div>
        {caps.monitor.programmable &&
          aspects.length > 1 &&
          row(
            t('videoSettings.aspect'),
            <Select
              className="w-full"
              aria-label={t('videoSettings.aspect')}
              value={aspect}
              options={aspectOptions}
              disabled={busy || !admin}
              onChange={(value: string) => {
                const choice = choices.find(
                  (c) => !c.portrait && c.aspect === value && c.available
                );
                if (choice) setDraft((d) => withResolution(d, choice, caps));
              }}
            />
          )}
        {row(
          t('videoSettings.resolution'),
          <Select
            className="w-full"
            aria-label={t('videoSettings.resolution')}
            value={current?.key ?? 'custom'}
            options={resolutionOptions}
            disabled={busy || !admin}
            onChange={(key: string) => {
              const choice = choices.find((c) => c.key === key);
              if (choice) setDraft((d) => withResolution(d, choice, caps));
            }}
          />,
          caps.monitor.programmable
            ? t(
                caps.monitor.requiresPowerCycle
                  ? 'videoSettings.cubeMonitorHint'
                  : 'videoSettings.modeHint'
              )
            : t('videoSettings.monitorUnavailable')
        )}
        {row(
          t('videoSettings.fpsOverride'),
          <Select
            className="w-full"
            aria-label={t('videoSettings.fpsOverride')}
            value={legacyRate ? 0 : draft.fps || null}
            options={rateOptions}
            disabled={busy || !admin || rateOptions.length === 0}
            onChange={(value: number) => {
              if (!value) return;
              setDraft((d) => ({
                ...d,
                fps: value,
                syncRefresh: savedMismatch && value === saved.fps ? true : undefined
              }));
            }}
          />,
          delivered < draft.fps
            ? t('videoSettings.fpsDelivered', {
                fps: delivered,
                size: size(out.width, out.height) || '—'
              })
            : t(
                caps.monitor.followsStreamRate
                  ? 'videoSettings.frameRateHint'
                  : 'videoSettings.frameRateFixedHint',
                {
                  value: maxFps
                }
              )
        )}
        {mjpeg
          ? row(
              t('screen.quality'),
              <Select
                className="w-full"
                aria-label={t('screen.quality')}
                value={draft.quality}
                disabled={busy || !admin}
                onChange={(value: number) => change('quality', value)}
                options={QUALITY_CHOICES.map((value) => ({ value, label: `${value}%` }))}
              />
            )
          : row(
              t('videoSettings.bitrate'),
              <Select
                className="w-full"
                aria-label={t('videoSettings.bitrate')}
                value={draft.bitRate}
                disabled={busy || !admin}
                onChange={(value: number) => change('bitRate', value)}
                options={[
                  { value: BITRATE_AUTO, label: t('videoSettings.bitrateAuto') },
                  ...BITRATE_CHOICES.map((value) => ({ value, label: mbps(value) }))
                ]}
              />,
              t('videoSettings.bitrateCeiling')
            )}
        {!mjpeg &&
          row(
            t('screen.codec'),
            <Select
              className="w-full"
              aria-label={t('screen.codec')}
              value={draft.codec}
              disabled={busy || !admin}
              onChange={(value) => change('codec', value)}
              options={(['h265', 'h264'] as const).map((value) => {
                const playable =
                  value === 'h264' ||
                  (draft.transport === 'direct' ? browser.directH265 : browser.webrtcH265);
                // H.264 encodes up to 2560x1440 (1080x1920 in portrait): not
                // with this draft's picture.
                const tooLarge =
                  value === 'h264' ? h264BlockReason({ ...draft, codec: value }, caps) : undefined;
                return {
                  value,
                  label: withReason(
                    value === 'h265' ? 'H.265 / HEVC' : 'H.264 / AVC',
                    !playable
                      ? 'browser'
                      : (tooLarge ?? (value === draft.codec ? issues.codec : undefined))
                  ),
                  disabled: !playable || !!tooLarge
                };
              })}
            />,
            t('videoSettings.codecHint')
          )}
      </section>

      <section className="space-y-3">
        <div>
          <PanelTitle>{t('videoSettings.browserSection')}</PanelTitle>
          <p className="text-fg-muted m-0 text-xs leading-relaxed">
            {t('videoSettings.browserSectionHint')}
          </p>
        </div>
        {row(
          t('videoSettings.transport'),
          <Select
            className="w-full"
            aria-label={t('screen.video')}
            value={draft.transport}
            disabled={busy}
            onChange={(value) => change('transport', value)}
            options={(['direct', 'webrtc', 'mjpeg'] as const).map((value) => {
              const blocked = value === draft.transport ? issues.transport : undefined;
              const noBrowser =
                value !== 'mjpeg' && !(value === 'direct' ? browser.direct : browser.webrtc);
              const noMjpeg = value === 'mjpeg' && mjpegBlocked(draft, caps);
              return {
                value,
                label: withReason(
                  transportNames[value],
                  noBrowser ? 'browser' : noMjpeg ? 'mjpeg-4k' : blocked
                ),
                disabled: noBrowser || noMjpeg
              };
            })}
          />,
          admin
            ? `${t(`videoSettings.transportHint.${draft.transport}`)} ${t('videoSettings.deviceTransportHint')}`
            : t(`videoSettings.transportHint.${draft.transport}`)
        )}
        {otherDeviceTransport && (
          <Alert
            type="info"
            className="text-xs"
            title={t('videoSettings.deviceTransport', {
              transport: transportNames[deviceTransport]
            })}
            action={
              <Button
                size="small"
                type="link"
                disabled={busy}
                onClick={() => void makeDeviceTransport()}
              >
                {t('videoSettings.deviceTransportUse', {
                  transport: transportNames[saved.transport]
                })}
              </Button>
            }
          />
        )}
        {draft.transport === 'direct' &&
          row(
            t('videoSettings.player'),
            <Select
              className="w-full"
              aria-label={t('videoSettings.player')}
              value={draft.directPlayback}
              disabled={busy}
              onChange={(value) => change('directPlayback', value)}
              options={[
                { value: 'paced', label: t('videoSettings.directSmooth') },
                { value: 'immediate', label: t('videoSettings.directImmediate') }
              ]}
            />,
            t(
              draft.directPlayback === 'immediate'
                ? 'videoSettings.directImmediateHint'
                : 'videoSettings.directSmoothHint'
            )
          )}
        {row(
          t('videoSettings.smoothing'),
          <Select
            className="w-full"
            aria-label={t('videoSettings.smoothing')}
            value={draft.videoSmoothing}
            disabled={busy}
            onChange={(value) => change('videoSmoothing', value)}
            options={[
              {
                value: 'webgl',
                label: browser.webgl
                  ? t('videoSettings.smoothingWebgl')
                  : `${t('videoSettings.smoothingWebgl')} — ${t('videoSettings.smoothingUnsupported')}`,
                disabled: !browser.webgl
              },
              {
                value: 'canvas',
                label: browser.canvas
                  ? t('videoSettings.smoothingCanvas')
                  : `${t('videoSettings.smoothingCanvas')} — ${t('videoSettings.smoothingUnsupported')}`,
                disabled: !browser.canvas
              },
              { value: 'off', label: t('videoSettings.smoothingOff') }
            ]}
          />,
          t(
            draft.videoSmoothing === 'webgl'
              ? 'videoSettings.smoothingWebglHint'
              : draft.videoSmoothing === 'canvas'
                ? 'videoSettings.smoothingCanvasHint'
                : 'videoSettings.smoothingOffHint'
          )
        )}
      </section>

      <Collapse
        ghost
        items={[
          {
            key: 'advanced',
            label: t('videoSettings.advanced'),
            children: (
              <div className="space-y-3">
                {row(
                  t('videoSettings.streamResolution'),
                  <Select
                    className="w-full"
                    aria-label={t('videoSettings.streamResolution')}
                    value={draft.height}
                    disabled={busy || !admin}
                    onChange={(value) => change('height', value)}
                    options={caps.stream.limits.map((limit) => ({
                      value: limit.height,
                      label: withReason(
                        limit.height
                          ? t('videoSettings.atMost', { value: `${limit.height}p` })
                          : t('videoSettings.sameAsInput'),
                        limit.available ? undefined : limit.reason
                      ),
                      disabled: !limit.available
                    }))}
                  />,
                  out.width
                    ? t('videoSettings.streamSize', { value: size(out.width, out.height) })
                    : undefined
                )}
                {!mjpeg &&
                  directCaptureApplies(draft, directCapture) &&
                  row(
                    t('videoSettings.viDirect'),
                    <Switch
                      // row() stacks controls in a flex column, which would stretch it.
                      className="self-start"
                      aria-label={t('videoSettings.viDirect')}
                      checked={draft.hevcDirect === true}
                      disabled={busy || !admin}
                      onChange={(value) => change('hevcDirect', value)}
                    />,
                    t(
                      draft.codec === 'h265'
                        ? 'videoSettings.hevcDirectHint'
                        : 'videoSettings.viDirectH264Hint'
                    )
                  )}
                {mjpeg &&
                  row(
                    t('videoSettings.mjpegChroma'),
                    <Select
                      className="w-full"
                      aria-label={t('videoSettings.mjpegChroma')}
                      value={draft.mjpegChroma}
                      disabled={busy || !admin}
                      onChange={(value) => change('mjpegChroma', value)}
                      options={[
                        { value: 420, label: t('videoSettings.mjpegChroma420') },
                        { value: 422, label: t('videoSettings.mjpegChroma422') }
                      ]}
                    />,
                    t('videoSettings.mjpegChromaHint')
                  )}
                {mjpeg &&
                  row(
                    t('screen.frameDetect'),
                    <Switch
                      // row() stacks controls in a flex column, which would stretch it.
                      className="self-start"
                      aria-label={t('screen.frameDetect')}
                      checked={draft.frameDetect}
                      disabled={busy || !admin}
                      onChange={(value) => change('frameDetect', value)}
                    />,
                    t('screen.frameDetectTip')
                  )}
                {admin && (
                  <div className={busy ? 'pointer-events-none opacity-40' : ''}>
                    <Reset />
                  </div>
                )}
              </div>
            )
          }
        ]}
      />

      {admin && caps.monitor.programmable && caps.monitor.identity !== undefined && (
        <Collapse
          ghost
          items={[
            {
              key: 'identity',
              label: t('videoSettings.identity.title'),
              children: (
                <MonitorIdentityFields
                  value={draft.identity}
                  onChange={(value) => change('identity', value)}
                  disabled={busy}
                  row={row}
                />
              )
            }
          ]}
        />
      )}

      <div className="border-line sticky bottom-0 z-10 space-y-2 border-t bg-neutral-900 py-3">
        {dirty && (changes.monitorRewrite || changes.reconnect) && (
          <ul className="text-warning space-y-1 text-xs" role="status">
            {modeRewrite && (
              <li>
                {t('videoSettings.changeMonitor', {
                  monitor: `${size(target.width, target.height) || t('videoSettings.automatic')}${target.refresh ? ` · ${hz(target.refresh)}` : ''}`
                })}
              </li>
            )}
            {draft.identity !== saved.identity && (
              <li>
                {draft.identity
                  ? t('videoSettings.identity.change')
                  : t('videoSettings.identity.changeNanokvm')}
              </li>
            )}
            {changes.reconnect && <li>{t('videoSettings.changeReload')}</li>}
          </ul>
        )}
        <div className="flex flex-wrap items-center gap-3">
          <Button
            type="primary"
            loading={busy}
            disabled={!dirty || !valid}
            onClick={() => void apply()}
          >
            {t('videoSettings.apply')}
          </Button>
          <Button disabled={!dirty || busy} onClick={() => setDraft(saved)}>
            {t('videoSettings.discard')}
          </Button>
          <span className="text-fg-muted text-xs" role="status">
            {dirty ? (valid ? t('videoSettings.pending') : t('videoSettings.invalid')) : ''}
          </span>
        </div>
      </div>
    </div>
  );
};
