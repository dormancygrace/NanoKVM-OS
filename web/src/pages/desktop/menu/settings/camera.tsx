import { lazy, Suspense, useCallback, useEffect, useRef, useState, type ReactNode } from 'react';
import { useAuth } from '@/contexts/auth.ts';
import { Button, Select, Slider, Switch } from 'antd';
import clsx from 'clsx';
import {
  ChevronDownIcon,
  ChevronLeftIcon,
  ChevronRightIcon,
  ChevronUpIcon,
  FlipHorizontal2Icon,
  MaximizeIcon,
  MinusIcon,
  PlusIcon,
  RotateCcwIcon,
  SlidersHorizontalIcon,
  StampIcon,
  Volume2Icon
} from 'lucide-react';
import { useTranslation } from 'react-i18next';

import {
  cameraStreamUrl,
  getCamera,
  getCameraDetails,
  setCameraControl,
  setCameraFormat,
  setMicControl,
  type CameraCodec,
  type CameraControl,
  type CameraDetails,
  type CameraFormat,
  type CameraSize,
  type CameraSummary,
  type MicControl
} from '@/api/camera.ts';
import { pollWhileVisible } from '@/lib/visible-poll.ts';
import { useCameraAudio } from '@/hooks/useCameraAudio.ts';
import { useCameraVideo } from '@/hooks/useCameraVideo.ts';

// The watermark's editor, as Settings > Video > Watermark loads it: only
// when it is opened.
const WatermarkPage = lazy(() =>
  import('./video/watermark.tsx').then((module) => ({ default: module.WatermarkPage }))
);

// V4L2 controls shown over the picture instead of in the settings panel.
const PAN = 0x9a0908;
const TILT = 0x9a0909;
const ZOOM = 0x9a090d;
const onPicture = new Set([PAN, TILT, ZOOM]);

const mirrorKey = 'nanokvm-camera-mirror';
const panelKey = 'nanokvm-camera-panel';

// A view choice kept by this browser.
const useStoredFlag = (key: string, fallback: boolean) => {
  const [on, setOn] = useState(() => {
    const v = localStorage.getItem(key);
    return v === null ? fallback : v === '1';
  });
  const set = (next: boolean) => {
    setOn(next);
    localStorage.setItem(key, next ? '1' : '0');
  };
  return [on, set] as const;
};

// The picture of a USB camera on the port in the host role, its microphone
// and its controls (server-cpp/src/video/camera.cpp). Opened from the sidebar.
// A bar on top, the picture in all the room left, settings in a panel beside
// it so the picture stays whole while they change.
export const Camera = () => {
  const { t } = useTranslation();
  const { account } = useAuth();
  const isAdmin = account.role === 'admin';
  const [summary, setSummary] = useState<CameraSummary | null>(null);
  const [details, setDetails] = useState<CameraDetails | null>(null);
  const [busy, setBusy] = useState(false);
  const [failure, setFailure] = useState('');
  // Mirrored unless turned off: the C200 and most UVC cameras have no flip
  // control, and flipping in the browser costs the device nothing.
  const [mirrored, setMirrored] = useStoredFlag(mirrorKey, true);
  const [panel, setPanel] = useStoredFlag(panelKey, false);
  // The camera's watermark is edited in place of the picture.
  const [watermark, setWatermark] = useState(false);
  const present = summary?.present === true;

  useEffect(() => {
    let live = true;
    const refresh = () =>
      getCamera()
        .then((rsp) => live && rsp.code === 0 && setSummary(rsp.data))
        .catch(() => undefined);
    void refresh();
    const stop = pollWhileVisible(() => void refresh(), 5000);
    return () => {
      live = false;
      stop();
    };
  }, []);

  // Read again when the format changes elsewhere (another page or
  // administrator): the codec decides how the picture comes.
  useEffect(() => {
    if (!present) {
      setDetails(null);
      return;
    }
    let live = true;
    getCameraDetails()
      .then((rsp) => live && rsp.code === 0 && setDetails(rsp.data))
      .catch(() => undefined);
    return () => {
      live = false;
    };
  }, [present, summary?.name, summary?.formatRevision, summary?.watermark]);

  const apply = useCallback(
    async (request: () => Promise<{ code: number; msg: string; data: CameraDetails }>) => {
      setBusy(true);
      setFailure('');
      try {
        const rsp = await request();
        if (rsp.code === 0) setDetails(rsp.data);
        else setFailure(rsp.msg);
      } catch {
        setFailure(t('camera.failed'));
      } finally {
        setBusy(false);
      }
    },
    [t]
  );

  // The pad runs ahead of the camera, whose answer takes 0.2-0.4 s on the C200:
  // a press moves the shown value at once, and the newest value of each control
  // goes out when the request before it returns, so quick presses add up
  // instead of being lost while the page waited.
  const wanted = useRef(new Map<number, number>());
  const sending = useRef(false);
  const [ahead, setAhead] = useState<Record<number, number>>({});
  useEffect(() => {
    setAhead({});
    return () => {
      // A later camera or login starts with its own queue. A pending response
      // from this one must not update the new camera or send its next command.
      wanted.current.clear();
      wanted.current = new Map();
      sending.current = false;
    };
  }, [present, summary?.name, isAdmin]);

  const sendView = useCallback(async () => {
    if (sending.current) return;
    const queue = wanted.current;
    sending.current = true;
    setFailure('');
    for (let next = queue.entries().next(); !next.done; next = queue.entries().next()) {
      const [id, value] = next.value;
      queue.delete(id);
      const rsp = await setCameraControl(id, value).catch(() => null);
      if (wanted.current !== queue) return;
      if (rsp?.code === 0) setDetails(rsp.data);
      else setFailure(rsp?.msg || t('camera.failed'));
    }
    sending.current = false;
    setAhead({});
  }, [t]);
  const setView = (id: number, value: number) => {
    wanted.current.set(id, value);
    setAhead((a) => ({ ...a, [id]: value }));
    void sendView();
  };

  if (!summary) return null;
  if (!present)
    return (
      <div className="text-fg-muted p-6 text-sm">
        <div className="text-fg-strong mb-1 text-base font-semibold">{t('camera.none')}</div>
        {t('camera.noneHint')}
      </div>
    );

  const locked = !isAdmin || busy;
  const settingsLocked = locked || Object.keys(ahead).length > 0;
  // With the watermark on, the device mirrors the picture (the watermark stays
  // readable): no flip here, and nothing to turn.
  const deviceMirrored = details?.watermark === true;
  const control = (id: number) => details?.controls.find((c) => c.id === id && !c.inactive);
  const view = (id: number) => {
    const c = control(id);
    return c && ahead[id] !== undefined ? { ...c, value: ahead[id] } : c;
  };
  const setControl = (id: number, value: number) => void apply(() => setCameraControl(id, value));

  return (
    // The page's height less the bars and padding around it: a narrow window
    // has a title bar and the navigation below, a wide one the header.
    <div className="flex h-[calc(100dvh-8.75rem-env(safe-area-inset-bottom))] min-h-[320px] w-full flex-col gap-3 md:h-[calc(100dvh-7.5rem)]">
      <div className="flex flex-wrap items-center gap-x-4 gap-y-2 text-sm">
        <span className="text-fg-strong mr-auto truncate font-semibold">{summary.name}</span>
        {details && (
          <FormatPicker
            details={details}
            disabled={settingsLocked}
            onChange={(format) => void apply(() => setCameraFormat(format))}
          />
        )}
        {summary.audio && <Listen />}
        {!watermark && !deviceMirrored && (
          <ToolButton
            label={t('camera.mirror')}
            pressed={mirrored}
            onClick={() => setMirrored(!mirrored)}
          >
            <FlipHorizontal2Icon size={16} />
          </ToolButton>
        )}
        {!watermark && (
          <ToolButton label={t('camera.settings')} pressed={panel} onClick={() => setPanel(!panel)}>
            <SlidersHorizontalIcon size={16} />
          </ToolButton>
        )}
        {isAdmin && (
          <ToolButton
            label={t('camera.watermark.title')}
            pressed={watermark}
            onClick={() => setWatermark(!watermark)}
          >
            <StampIcon size={16} />
          </ToolButton>
        )}
      </div>
      {failure && (
        <div role="alert" className="text-warning text-sm">
          {failure}
        </div>
      )}
      {watermark && (
        <div className="min-h-0 flex-1 overflow-y-auto">
          <Suspense fallback={null}>
            <WatermarkPage
              camera={{ width: details?.format.width ?? 0, height: details?.format.height ?? 0 }}
            />
          </Suspense>
        </div>
      )}
      {/* Hidden, and without a format it plays nothing, while the watermark is edited. */}
      <div
        className={clsx('min-h-0 flex-1 flex-col gap-3 lg:flex-row', watermark ? 'hidden' : 'flex')}
      >
        <CameraPicture
          format={watermark ? undefined : details?.format}
          mirrored={mirrored && !deviceMirrored}
        >
          <ViewPad
            pan={view(PAN)}
            tilt={view(TILT)}
            zoom={view(ZOOM)}
            mirrored={mirrored || deviceMirrored}
            disabled={locked}
            onChange={setView}
          />
        </CameraPicture>
        {panel && details && (
          <div className="border-line bg-panel max-h-[40vh] shrink-0 space-y-5 overflow-y-auto rounded-lg border p-4 text-sm lg:max-h-none lg:w-80">
            {details.error && <div className="text-warning">{details.error}</div>}
            <MicSettings
              mic={details.mic}
              disabled={settingsLocked}
              onChange={(numid, value) => void apply(() => setMicControl(numid, value))}
            />
            <Section title={t('camera.controls')}>
              {details.controls
                // A menu with one entry is no choice, and may be a way out
                // with no way back: the C200 offers only manual exposure, its
                // automatic one being its default.
                .filter((c) => !onPicture.has(c.id) && (c.type !== 'menu' || c.menu.length > 1))
                .map((c) => (
                  <ControlRow
                    key={c.id}
                    control={c}
                    disabled={settingsLocked}
                    onChange={(value) => setControl(c.id, value)}
                  />
                ))}
            </Section>
          </div>
        )}
      </div>
    </div>
  );
};

const ToolButton = ({
  label,
  pressed,
  onClick,
  children
}: {
  label: string;
  pressed?: boolean;
  onClick: () => void;
  children: ReactNode;
}) => (
  <button
    type="button"
    title={label}
    aria-label={label}
    aria-pressed={pressed}
    className={clsx(
      'rounded-control flex size-8 cursor-pointer items-center justify-center border-0 p-0',
      pressed ? 'bg-active/15 text-active' : 'text-fg-muted hover:text-fg bg-transparent'
    )}
    onClick={onClick}
  >
    {children}
  </button>
);

// The picture filling the room it is given, at the camera's aspect ratio:
// H.264 over WebRTC in a <video>, MJPEG in an <img>. A failed MJPEG load is
// retried after a pause; its source is cleared on unmount so the connection
// (and the capture) ends.
const CameraPicture = ({
  format,
  mirrored,
  children
}: {
  format?: CameraFormat;
  mirrored: boolean;
  children: ReactNode;
}) => {
  const { t } = useTranslation();
  const image = useRef<HTMLImageElement | null>(null);
  const video = useRef<HTMLVideoElement | null>(null);
  const box = useRef<HTMLDivElement | null>(null);
  const [attempt, setAttempt] = useState(0);
  const [waiting, setWaiting] = useState(true);
  const formatKey = format ? `${format.width}x${format.height}@${format.fps}/${format.codec}` : '';
  const h264 = format?.codec === 'h264';
  const { playing, refused } = useCameraVideo(video, format, formatKey);
  const flip = mirrored ? { transform: 'scaleX(-1)' } : undefined;

  useEffect(() => {
    const img = image.current;
    if (!img || !formatKey || h264) return;
    let timer = 0;
    setWaiting(true);
    img.onload = () => setWaiting(false);
    img.onerror = () => {
      setWaiting(true);
      timer = window.setTimeout(() => setAttempt((n) => n + 1), 2000);
    };
    img.src = `${cameraStreamUrl()}?a=${attempt}&f=${encodeURIComponent(formatKey)}`;
    return () => {
      window.clearTimeout(timer);
      img.onload = null;
      img.onerror = null;
      img.removeAttribute('src');
      img.src = 'data:,';
    };
  }, [attempt, formatKey, h264]);

  return (
    // The picture stands on black whatever the page's theme: what is drawn
    // over it (the fullscreen button, the pan and zoom keys) keeps the dark
    // theme's colours.
    <div
      ref={box}
      className="theme-dark group relative min-h-0 min-w-0 flex-1 overflow-hidden rounded-lg bg-black"
    >
      {h264 ? (
        <video
          ref={video}
          aria-label={t('camera.title')}
          className="absolute inset-0 size-full object-contain"
          style={flip}
          muted
          autoPlay
          playsInline
          controls={false}
        />
      ) : (
        <img
          ref={image}
          alt={t('camera.title')}
          className="absolute inset-0 size-full object-contain"
          style={flip}
        />
      )}
      {(h264 ? !playing : waiting) && (
        <div className="text-fg-muted absolute inset-0 flex items-center justify-center p-4 text-center text-sm">
          {h264 && refused ? t('camera.refused') : t('camera.waiting')}
        </div>
      )}
      <button
        type="button"
        aria-label={t('camera.fullscreen')}
        title={t('camera.fullscreen')}
        className="text-fg rounded-control absolute top-2 right-2 flex size-8 cursor-pointer items-center justify-center border-0 bg-black/60 p-0 opacity-0 transition-opacity group-focus-within:opacity-100 group-hover:opacity-100"
        onClick={() => void box.current?.requestFullscreen?.().catch(() => undefined)}
      >
        <MaximizeIcon size={16} />
      </button>
      {children}
    </div>
  );
};

// Zoom and pan/tilt over the picture (digital on the C200: 1-4x, ±10°).
// Arrows move the view the way it is shown, so pan turns round when mirrored.
const ViewPad = ({
  pan,
  tilt,
  zoom,
  mirrored,
  disabled,
  onChange
}: {
  pan?: CameraControl;
  tilt?: CameraControl;
  zoom?: CameraControl;
  mirrored: boolean;
  disabled: boolean;
  onChange: (id: number, value: number) => void;
}) => {
  const { t } = useTranslation();
  if (!pan && !tilt && !zoom) return null;
  // A press moves pan/tilt one step of the camera (1° on the C200) and zoom a
  // fifteenth of its range (0.2x there): its own step is far finer.
  const step = (c: CameraControl, dir: number) => {
    const unit = c.step || 1;
    const s = c.id === ZOOM ? Math.max(unit, Math.round((c.max - c.min) / 15 / unit) * unit) : unit;
    const v = Math.min(c.max, Math.max(c.min, c.value + dir * s));
    if (v !== c.value) onChange(c.id, v);
  };
  const moved = [pan, tilt, zoom].some((c) => c && c.value !== c.defaultValue);
  const reset = () =>
    [pan, tilt, zoom].forEach(
      (c) => c && c.value !== c.defaultValue && onChange(c.id, c.defaultValue)
    );
  const key =
    'flex size-7 cursor-pointer items-center justify-center rounded-control border-0 bg-transparent p-0 text-fg hover:bg-white/15 disabled:cursor-default disabled:opacity-30';
  const panDir = mirrored ? -1 : 1;
  return (
    <div className="absolute right-3 bottom-3 flex items-end gap-2 opacity-60 transition-opacity group-focus-within:opacity-100 group-hover:opacity-100">
      {zoom && (
        <div className="flex flex-col items-center rounded-lg bg-black/60 p-1">
          <button
            type="button"
            className={key}
            disabled={disabled || zoom.value >= zoom.max}
            title={t('camera.zoomIn')}
            aria-label={t('camera.zoomIn')}
            onClick={() => step(zoom, 1)}
          >
            <PlusIcon size={16} />
          </button>
          <span className="text-fg py-0.5 text-[11px] tabular-nums">
            {(zoom.value / (zoom.min || 1)).toFixed(1)}×
          </span>
          <button
            type="button"
            className={key}
            disabled={disabled || zoom.value <= zoom.min}
            title={t('camera.zoomOut')}
            aria-label={t('camera.zoomOut')}
            onClick={() => step(zoom, -1)}
          >
            <MinusIcon size={16} />
          </button>
        </div>
      )}
      {(pan || tilt) && (
        <div className="grid grid-cols-3 rounded-lg bg-black/60 p-1">
          <span />
          <button
            type="button"
            className={key}
            disabled={disabled || !tilt}
            title={t('camera.up')}
            aria-label={t('camera.up')}
            onClick={() => tilt && step(tilt, 1)}
          >
            <ChevronUpIcon size={16} />
          </button>
          <span />
          <button
            type="button"
            className={key}
            disabled={disabled || !pan}
            title={t('camera.left')}
            aria-label={t('camera.left')}
            onClick={() => pan && step(pan, -panDir)}
          >
            <ChevronLeftIcon size={16} />
          </button>
          <button
            type="button"
            className={key}
            disabled={disabled || !moved}
            title={t('camera.resetView')}
            aria-label={t('camera.resetView')}
            onClick={reset}
          >
            <RotateCcwIcon size={14} />
          </button>
          <button
            type="button"
            className={key}
            disabled={disabled || !pan}
            title={t('camera.right')}
            aria-label={t('camera.right')}
            onClick={() => pan && step(pan, panDir)}
          >
            <ChevronRightIcon size={16} />
          </button>
          <span />
          <button
            type="button"
            className={key}
            disabled={disabled || !tilt}
            title={t('camera.down')}
            aria-label={t('camera.down')}
            onClick={() => tilt && step(tilt, -1)}
          >
            <ChevronDownIcon size={16} />
          </button>
          <span />
        </div>
      )}
    </div>
  );
};

// Hearing the camera in this browser: on/off and how loud it plays here.
const Listen = () => {
  const { t } = useTranslation();
  const { listening, playing, error, volume, setVolume, start, stop } = useCameraAudio();
  return (
    <div className="flex items-center gap-2">
      <Switch
        size="small"
        checked={listening}
        onChange={(on) => (on ? start() : stop())}
        aria-label={t('camera.listen')}
      />
      <span>{t('camera.listen')}</span>
      <Volume2Icon size={14} className="text-fg-muted ml-1 shrink-0" aria-hidden />
      <Slider
        className="w-24"
        min={0}
        max={100}
        value={volume}
        onChange={setVolume}
        aria-label={t('camera.volume')}
      />
      {listening && !playing && !error && (
        <span className="text-fg-muted text-xs">{t('camera.connecting')}</span>
      )}
      {error && (
        <span role="alert" className="text-warning text-xs">
          {t('camera.audioFailed')}
        </span>
      )}
    </div>
  );
};

const Section = ({ title, children }: { title: string; children: ReactNode }) => (
  <div>
    <div className="text-fg-muted mb-3 text-xs font-semibold tracking-wide uppercase">{title}</div>
    <div className="space-y-3">{children}</div>
  </div>
);

// The camera's own microphone gain. Its mute switch duplicates Listen and is
// shown only while it is off, so a muted camera can be heard again.
const MicSettings = ({
  mic,
  disabled,
  onChange
}: {
  mic: MicControl[];
  disabled: boolean;
  onChange: (numid: number, value: number) => void;
}) => {
  const { t } = useTranslation();
  const levels = mic.filter((c) => c.type === 'integer');
  const muted = mic.filter((c) => c.type === 'boolean' && c.value === 0);
  if (levels.length === 0 && muted.length === 0) return null;
  return (
    <Section title={t('camera.microphone')}>
      {muted.map((c) => (
        <label key={c.numid} className="flex items-center justify-between gap-3">
          <span className="text-warning">{t('camera.micMuted')}</span>
          <Switch
            size="small"
            checked={false}
            disabled={disabled}
            onChange={() => onChange(c.numid, 1)}
          />
        </label>
      ))}
      {levels.map((c) => (
        <MicRow
          key={c.numid}
          control={c}
          label={levels.length === 1 ? t('camera.micGain') : c.name}
          disabled={disabled}
          onChange={(value) => onChange(c.numid, value)}
        />
      ))}
    </Section>
  );
};

const FormatPicker = ({
  details,
  disabled,
  onChange
}: {
  details: CameraDetails;
  disabled: boolean;
  onChange: (format: CameraFormat) => void;
}) => {
  const { t } = useTranslation();
  const { format, formats, codecs } = details;
  const size = formats.find((s) => s.width === format.width && s.height === format.height);
  // The same size and rate in another codec where it has them.
  const nearest = (sizes: CameraSize[], width: number, height: number, codec: CameraCodec) => {
    const next = sizes.find((s) => s.width === width && s.height === height) ?? sizes[0];
    const fps = next.fps.includes(format.fps) ? format.fps : next.fps[0];
    return { width: next.width, height: next.height, fps, codec };
  };
  return (
    <div className="flex items-center gap-2">
      {codecs.length > 1 && (
        <Select
          size="small"
          className="w-24"
          aria-label={t('camera.codec')}
          title={t('camera.codec')}
          disabled={disabled}
          value={format.codec}
          options={codecs.map((c) => ({
            value: c.codec,
            label: c.codec === 'h264' ? 'H.264' : 'MJPEG'
          }))}
          onChange={(codec: CameraCodec) => {
            const sizes = codecs.find((c) => c.codec === codec)?.formats ?? [];
            if (sizes.length > 0) onChange(nearest(sizes, format.width, format.height, codec));
          }}
        />
      )}
      <Select
        size="small"
        className="w-32"
        aria-label={t('camera.resolution')}
        title={t('camera.resolution')}
        disabled={disabled || formats.length === 0}
        value={`${format.width}x${format.height}`}
        options={formats.map((s) => ({
          value: `${s.width}x${s.height}`,
          label: `${s.width} × ${s.height}`
        }))}
        onChange={(value: string) => {
          const next = formats.find((s) => `${s.width}x${s.height}` === value);
          if (next) onChange(nearest([next], next.width, next.height, format.codec));
        }}
      />
      {size && size.fps.length > 1 ? (
        <Select
          size="small"
          className="w-24"
          aria-label={t('camera.fps')}
          disabled={disabled}
          value={format.fps}
          options={size.fps.map((fps) => ({
            value: fps,
            label: t('camera.fpsValue', { value: fps })
          }))}
          onChange={(fps: number) => onChange({ ...format, fps })}
        />
      ) : (
        <span className="text-fg-muted">{t('camera.fpsValue', { value: format.fps })}</span>
      )}
    </div>
  );
};

const ControlRow = ({
  control,
  disabled,
  onChange
}: {
  control: CameraControl;
  disabled: boolean;
  onChange: (value: number) => void;
}) => {
  const { t } = useTranslation();
  const [value, setValue] = useState(control.value);
  useEffect(() => setValue(control.value), [control.value]);
  const off = disabled || control.readOnly || control.inactive;
  const reset =
    control.type !== 'button' && control.value !== control.defaultValue ? (
      <button
        type="button"
        disabled={off}
        title={t('camera.reset')}
        aria-label={t('camera.reset')}
        className="text-fg-muted hover:text-fg rounded-control flex size-5 cursor-pointer items-center justify-center border-0 bg-transparent p-0 disabled:cursor-default disabled:opacity-40"
        onClick={() => onChange(control.defaultValue)}
      >
        <RotateCcwIcon size={12} />
      </button>
    ) : null;

  if (control.type === 'button')
    return (
      <Button size="small" disabled={off} onClick={() => onChange(1)}>
        {control.name}
      </Button>
    );
  if (control.type === 'boolean')
    return (
      <label className="flex items-center justify-between gap-3">
        <span className={off ? 'opacity-50' : ''}>{control.name}</span>
        <Switch
          size="small"
          checked={value !== 0}
          disabled={off}
          onChange={(on) => onChange(on ? 1 : 0)}
        />
      </label>
    );
  if (control.type === 'menu')
    return (
      <div>
        <div className="mb-1 flex items-center justify-between gap-2">
          <span className={off ? 'opacity-50' : ''}>{control.name}</span>
          {reset}
        </div>
        <Select
          size="small"
          className="w-full"
          disabled={off}
          value={value}
          // A camera can report a value its menu does not name: shown as a number.
          options={[
            ...control.menu.map((m) => ({ value: m.value, label: m.name })),
            ...(control.menu.some((m) => m.value === value) ? [] : [{ value, label: `${value}` }])
          ]}
          onChange={(v: number) => onChange(v)}
        />
      </div>
    );
  return (
    <div>
      <div className="flex items-center justify-between gap-2">
        <span className={off ? 'opacity-50' : ''}>{control.name}</span>
        <span className="flex items-center gap-2">
          <span className="text-fg-muted tabular-nums">{value}</span>
          {reset}
        </span>
      </div>
      <Slider
        min={control.min}
        max={control.max}
        step={control.step || 1}
        value={value}
        disabled={off}
        onChange={setValue}
        onChangeComplete={(v: number) => onChange(v)}
        aria-label={control.name}
      />
    </div>
  );
};

const MicRow = ({
  control,
  label,
  disabled,
  onChange
}: {
  control: MicControl;
  label: string;
  disabled: boolean;
  onChange: (value: number) => void;
}) => {
  const [value, setValue] = useState(control.value);
  useEffect(() => setValue(control.value), [control.value]);
  return (
    <div>
      <div className="flex items-center justify-between gap-2">
        <span>{label}</span>
        <span className="text-fg-muted tabular-nums">{value}</span>
      </div>
      <Slider
        min={control.min}
        max={control.max}
        step={control.step || 1}
        value={value}
        disabled={disabled}
        onChange={setValue}
        onChangeComplete={(v: number) => onChange(v)}
        aria-label={label}
      />
    </div>
  );
};
