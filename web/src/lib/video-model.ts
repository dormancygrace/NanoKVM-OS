// Video settings model: device capabilities, the draft a user edits, video
// modes, validation with reasons, and what applying a draft changes.
// Pure functions without hardware or page imports, so tests can run them
// directly.

import {
  identityFromKey,
  identityIssue,
  identityRequest,
  type MonitorIdentity
} from './monitor-identity';

// 'video-memory': the booted video memory cannot capture it, on a device that
// has not restarted since the update to the shared video memory.
export type Reason =
  | 'video-memory'
  | 'receiver'
  | 'browser'
  | 'codec'
  | 'transport'
  | 'encoder'
  | 'portrait'
  | 'range'
  | 'mjpeg-4k'
  | 'h264-4k'
  | 'identity';

export type MonitorMode = {
  // The value of the monitor setting: the height of a 16:9 or 16:10 profile,
  // the width of a 21:9 or 8:9 one; absent on older servers (then the height).
  id?: number;
  height: number;
  width: number;
  // 16:9, 16:10, 21:9 or 8:9; absent on older servers (16:9).
  aspect?: string;
  // Auto (height 0): the size it stands for, 0 when it is the stock profile.
  effectiveWidth?: number;
  effectiveHeight?: number;
  rates: number[];
  // The codecs this monitor can be encoded with at the Auto stream limit;
  // absent on older servers.
  codecs?: string[];
  available: boolean;
  reason?: Reason;
};

export type PortraitProfile = {
  // The value of the portrait setting: the height of a 9:16 profile, the width
  // of any other.
  resolution: number;
  width: number;
  // Absent on older servers, which offer 9:16 only (then resolution).
  height?: number;
  // The ratio of the landscape monitor turned upright: 16:9, 16:10 or 21:9;
  // absent on older servers (16:9).
  aspect?: string;
  rate: number;
  rates?: number[];
  codecs: string[];
  transports: string[];
  available: boolean;
  reason?: Reason;
};

export type StreamLimit = { height: number; width: number; available: boolean; reason?: Reason };
// MJPEG for the current capture; maxSide is the longest input side it can run
// with. Absent on a server that does not restrict it.
// tiles: the server sends changed tiles over /api/stream/mjpeg/tiles.
export type MjpegCapability = {
  available: boolean;
  reason?: Reason;
  maxSide: number;
  tiles?: boolean;
};
// H.264 for the current capture and stream limit: it encodes pictures up to
// maxLongSide wide and maxHeight high. Absent on a server that does not
// restrict it.
export type H264Capability = {
  available: boolean;
  reason?: Reason;
  maxLongSide: number;
  maxHeight: number;
  maxMacroblocksPerSecond?: number;
};
export type RateTier = { longSide: number; shortSide: number; fps: number };

export type VideoCapabilities = {
  mjpegChromaSelectable?: boolean;
  // receiver: the HDMI receiver chip, e.g. LT6911UXC; absent or empty if unknown.
  input: { width: number; height: number; fps: number; maxFps: number; receiver?: string };
  monitor: {
    programmable: boolean;
    requiresPowerCycle: boolean;
    // A Cube or Lite whose start keeps the programmed rate (refreshHz), which
    // can differ from the saved stream rate. Absent on older servers, where
    // requiresPowerCycle stands for it.
    refreshKept?: boolean;
    powerCyclePending: boolean;
    followsStreamRate: boolean;
    selected: number;
    refreshHz: number;
    // A Cube or Lite without a recorded receiver profile. Its EDID is unknown,
    // including unrecorded writes by older software. Absent on older servers.
    stockProfile?: boolean;
    // The identity the profiles carry instead of NanoKVM's own; null for
    // NanoKVM's, absent on older servers (which cannot change it).
    identity?: MonitorIdentity | null;
    modes: MonitorMode[];
    // Absent on older servers, which offer 16:9 only.
    aspects?: string[];
    portrait: { enabled: boolean; resolution: number; profiles: PortraitProfile[] };
  };
  stream: {
    limits: StreamLimit[];
    rateTiers: RateTier[];
    minFps: number;
    maxFps: number;
    mjpeg?: MjpegCapability;
    h264?: H264Capability;
    // The device transport; absent on older servers.
    transport?: Transport;
  };
  transports: Record<Transport, string[]>;
  videoMemoryMiB: number;
};

export type Transport = 'direct' | 'webrtc' | 'mjpeg';
export type Codec = 'h264' | 'h265';
export type DirectPlayback = 'paced' | 'immediate';

// What this browser can play; probed once by the page.
export type BrowserSupport = {
  direct: boolean;
  webrtc: boolean;
  directH265: boolean;
  webrtcH265: boolean;
};

export type VideoDraft = {
  monitor: number; // 0 is Auto
  portrait: number; // 0 is landscape, otherwise the portrait profile's resolution
  height: number; // stream limit, 0 is the input size
  fps: number;
  // Explicitly apply a saved stream rate to a legacy, independent EDID.
  syncRefresh?: boolean;
  transport: Transport;
  codec: Codec;
  bitRate: number; // kbit/s, H.264/H.265; BITRATE_AUTO is Auto
  quality: number; // percent, MJPEG
  mjpegChroma: number;
  // Video straight from the capture buffer instead of through VPSS (API name
  // hevcDirect); null when neither H.265 nor H.264 can read capture frames.
  hevcDirect: boolean | null;
  directPlayback: DirectPlayback;
  frameDetect: boolean;
  // The monitor identity as identityKey: '' is NanoKVM's own.
  identity: string;
};

const FPS_CHOICES = [120, 75, 60, 50, 40, 30];
export const BITRATE_CHOICES = [20000, 15000, 12000, 10000, 8000, 5000, 3000, 2000, 1000];
// The Auto bit rate, as a draft and POST /api/vm/video carry it: up to the highest choice, lowered by the device
// while the viewers' connections cannot carry it. A number from the list is kept whoever watches.
export const BITRATE_AUTO = 0;

// The size a monitor setting stands for (Auto included).
function monitorSize(mode: MonitorMode | undefined) {
  if (!mode) return { width: 0, height: 0 };
  return mode.height
    ? { width: mode.width, height: mode.height }
    : { width: mode.effectiveWidth ?? 0, height: mode.effectiveHeight ?? 0 };
}
export const QUALITY_CHOICES = [100, 80, 60, 50];

// Server stream type: what the device encodes for this draft.
function streamType(draft: Pick<VideoDraft, 'transport' | 'codec'>) {
  return draft.transport === 'mjpeg' ? 0 : draft.codec === 'h265' ? 2 : 1;
}

// Both codecs can read NV21 capture directly. H.265 can also use packed input.
export type DirectCapture = { h264: boolean; h265: boolean };

// Whether the "straight from capture" switch applies to the draft's stream.
export function directCaptureApplies(
  draft: Pick<VideoDraft, 'transport' | 'codec' | 'hevcDirect'>,
  direct: DirectCapture
) {
  if (draft.transport === 'mjpeg' || draft.hevcDirect === null) return false;
  return draft.codec === 'h265' ? direct.h265 : direct.h264;
}

// VI measures a 50 Hz input as 50 or 51 fps; show the nominal rate.
// Where the H.264/H.265 encoder takes its frames (the server's videoPath,
// kvm_mmf.hpp): undefined without a video encoder, 'direct' straight from
// capture, else why it reads VPSS (a videoSettings.pathReason key).
const VIDEO_PATH_REASONS: Record<number, string> = {
  2: 'setting',
  3: 'rate',
  4: 'size',
  5: 'shared',
  6: 'unsupported',
  7: 'other',
  8: 'watermark'
};
export function videoPath(path: number | undefined): string | undefined {
  if (!path) return undefined;
  return path === 1 ? 'direct' : (VIDEO_PATH_REASONS[path] ?? 'other');
}

export function nominalRate(fps: number) {
  const nominal = [24, 25, 30, 40, 50, 60, 75, 120].find((rate) => Math.abs(rate - fps) <= 1);
  return nominal ?? fps;
}

export function rateLimit(tiers: RateTier[], width: number, height: number) {
  if (width <= 0 || height <= 0) return 120;
  const longer = Math.max(width, height);
  const shorter = Math.min(width, height);
  for (const tier of tiers) {
    if (tier.longSide === 0 || (longer <= tier.longSide && shorter <= tier.shortSide)) {
      return tier.fps;
    }
  }
  return tiers[0]?.fps ?? 120;
}

function portraitProfile(caps: VideoCapabilities, resolution: number) {
  return caps.monitor.portrait.profiles.find((p) => p.resolution === resolution);
}

function portraitSize(profile: PortraitProfile | undefined) {
  return { width: profile?.width ?? 0, height: profile?.height ?? profile?.resolution ?? 0 };
}

export const DEFAULT_ASPECT = '16:9';

// The monitor setting of a mode (see MonitorMode.id).
function modeId(mode: MonitorMode) {
  return mode.id ?? mode.height;
}

function monitorMode(caps: VideoCapabilities, id: number) {
  return caps.monitor.modes.find((m) => modeId(m) === id);
}

// The aspect ratios the monitor offers, 16:9 first.
export function monitorAspects(caps: VideoCapabilities) {
  return caps.monitor.aspects?.length ? caps.monitor.aspects : [DEFAULT_ASPECT];
}

// The size the encoder produces: the input fitted into the stream limit, never
// enlarged. The limit's box stands upright for a portrait input, at least a
// third taller than wide (native stream_size, server-cpp/src/video/screen.cpp);
// an 8:9 monitor is fitted into the landscape box.
export function streamSize(draft: VideoDraft, caps: VideoCapabilities, pro = false) {
  const { width, height } = caps.input;
  const limit = caps.stream.limits.find((l) => l.height === draft.height);
  if (!width || !height) return { width: limit?.width ?? 0, height: draft.height };
  if (!draft.height || !limit) return { width, height };
  const portrait = width * 4 <= height * 3;
  const [boxWidth, boxHeight] = portrait
    ? [draft.height, limit.width]
    : [limit.width, draft.height];
  // SG2002 derives the portrait height from the rounded width. Its legacy
  // 1088-wide profile has a 64-pixel stride and keeps full size at FHD.
  if (portrait && !pro) {
    if (width === 1088 && height === 1920 && boxWidth >= 1080 && boxHeight >= 1920)
      return { width, height };
    const mask = width === 1088 ? ~63 : ~1;
    const fitted = Math.min(width, boxWidth, (width * boxHeight) / height) & mask;
    return { width: fitted, height: ((height * fitted) / width) & ~1 };
  }
  if (width <= boxWidth && height <= boxHeight) return { width, height };
  // The Pro fits both axes first, then aligns the width to four pixels
  // (output_size and the two readers in kvm_pro.c).
  if (boxWidth * height <= boxHeight * width)
    return { width: boxWidth, height: ((height * boxWidth) / width) & ~1 };
  return { width: ((width * boxHeight) / height) & (pro ? ~3 : ~1), height: boxHeight };
}

// The frame rate the device delivers for a draft: the request within the
// limits of the input and output sizes and of a portrait profile.
export function effectiveFps(draft: VideoDraft, caps: VideoCapabilities, pro = false) {
  const out = streamSize(draft, caps, pro);
  let fps = Math.min(
    draft.fps,
    rateLimit(caps.stream.rateTiers, caps.input.width, caps.input.height),
    rateLimit(caps.stream.rateTiers, out.width, out.height)
  );
  if (caps.input.maxFps > 0) fps = Math.min(fps, caps.input.maxFps);
  const blocks = caps.stream.h264?.maxMacroblocksPerSecond;
  if (blocks && draft.transport !== 'mjpeg' && draft.codec === 'h264' && out.width && out.height) {
    const perFrame = Math.ceil(out.width / 16) * Math.ceil(out.height / 16);
    fps = Math.min(fps, Math.floor(blocks / perFrame));
  }
  if (draft.portrait) {
    const profile = portraitProfile(caps, draft.portrait);
    if (profile) fps = Math.min(fps, profile.rate);
  }
  return fps;
}

// The monitor the source will see: size and refresh rate. With a rate-following
// monitor the refresh is the slowest offered rate not below the stream rate.
// The programmed rate can differ from the saved stream rate: older Cube/Lite
// firmware could leave 90 Hz programmed at 60 fps.
export function refreshKept(caps: VideoCapabilities) {
  return caps.monitor.refreshKept ?? caps.monitor.requiresPowerCycle;
}

export function monitorTarget(draft: VideoDraft, caps: VideoCapabilities) {
  const profile = draft.portrait ? portraitProfile(caps, draft.portrait) : undefined;
  const mode = draft.portrait ? undefined : monitorMode(caps, draft.monitor);
  const rates = profile ? (profile.rates ?? [profile.rate]) : (mode?.rates ?? []);
  let refresh = rates[0] ?? 0;
  if (caps.monitor.followsStreamRate) {
    for (const rate of rates) if (rate >= draft.fps) refresh = rate;
  }
  return draft.portrait
    ? { ...portraitSize(profile), refresh }
    : { width: mode?.width ?? 0, height: mode?.height || draft.monitor, refresh };
}

// Whether MJPEG cannot run for a draft: the input it leads to (draftInput) is
// longer than the server allows, whatever the stream limit is. Mirrors the
// server, which refuses it.
export function mjpegBlocked(draft: VideoDraft, caps: VideoCapabilities) {
  const maxSide = caps.stream.mjpeg?.maxSide;
  if (!maxSide) return false;
  const input = draftInput(draft, caps);
  if (!input.width || !input.height) return false;
  return Math.max(input.width, input.height) > maxSide;
}

// The input a draft leads to: the portrait profile or monitor it writes, the
// saved monitor when it turns portrait off, else the current input.
function draftInput(draft: VideoDraft, caps: VideoCapabilities) {
  const { monitor } = caps;
  if (!monitor.programmable) return caps.input;
  if (draft.portrait) {
    if (monitor.portrait.enabled && monitor.portrait.resolution === draft.portrait)
      return caps.input;
    return portraitSize(portraitProfile(caps, draft.portrait));
  }
  if (monitor.portrait.enabled || draft.monitor !== monitor.selected)
    return monitorSize(monitorMode(caps, draft.monitor));
  return caps.input;
}

// Why H.264 cannot encode a draft, undefined when it can: the picture it
// streams (its input within the stream limit) is larger than the server
// allows, 2560x1440 or 1080x1920 in portrait. A 3840x2160 input needs H.265
// or a stream limit of 1440 or lower ('h264-4k'); a taller portrait, such as
// 1440x2560, H.265 or a limit of 1080 or lower ('portrait'). Mirrors the
// server, which refuses it.
export function h264BlockReason(draft: VideoDraft, caps: VideoCapabilities): Reason | undefined {
  const h264 = caps.stream.h264;
  if (!h264?.maxLongSide || !h264.maxHeight) return undefined;
  const input = draftInput(draft, caps);
  if (!input.width || !input.height) return undefined;
  const out = streamSize(draft, { ...caps, input: { ...caps.input, ...input } });
  if (Math.max(out.width, out.height) <= h264.maxLongSide && out.height <= h264.maxHeight)
    return undefined;
  return out.height > out.width ? 'portrait' : 'h264-4k';
}

export function h264Blocked(draft: VideoDraft, caps: VideoCapabilities) {
  return h264BlockReason(draft, caps) !== undefined;
}

// A profile's codec list describes its unscaled picture. New servers also
// report H.264 output limits, so a lower stream size can make it playable.
function portraitCodecAllowed(
  draft: VideoDraft,
  caps: VideoCapabilities,
  profile: PortraitProfile
) {
  return (
    profile.codecs.includes(draft.codec) ||
    (draft.codec === 'h264' && !!caps.stream.h264 && !h264Blocked(draft, caps))
  );
}

function codecPlayable(browser: BrowserSupport, transport: Transport, codec: Codec) {
  if (transport === 'mjpeg' || codec === 'h264') return true;
  return transport === 'direct' ? browser.directH265 : browser.webrtcH265;
}

function transportPlayable(browser: BrowserSupport, transport: Transport) {
  return transport === 'mjpeg' || (transport === 'direct' ? browser.direct : browser.webrtc);
}

// Why a choice is unavailable for a draft; undefined when it is fine.
type DraftIssues = Partial<
  Record<'monitor' | 'portrait' | 'height' | 'fps' | 'transport' | 'codec' | 'identity', Reason>
>;

export function draftIssues(
  draft: VideoDraft,
  caps: VideoCapabilities,
  browser: BrowserSupport
): DraftIssues {
  const issues: DraftIssues = {};
  if (draft.portrait) {
    const profile = portraitProfile(caps, draft.portrait);
    if (!profile || !profile.available) issues.portrait = profile?.reason ?? 'receiver';
    else if (!profile.transports.includes(draft.transport)) issues.transport = 'portrait';
    else if (draft.transport !== 'mjpeg' && !portraitCodecAllowed(draft, caps, profile))
      issues.codec = 'portrait';
  } else {
    const mode = monitorMode(caps, draft.monitor);
    if (!mode || !mode.available) issues.monitor = mode?.reason ?? 'receiver';
  }
  const limit = caps.stream.limits.find((l) => l.height === draft.height);
  if (!limit || !limit.available) issues.height = limit?.reason ?? 'video-memory';
  if (
    !Number.isInteger(draft.fps) ||
    draft.fps < caps.stream.minFps ||
    draft.fps > caps.stream.maxFps
  ) {
    issues.fps = 'range';
  }
  if (!issues.transport && !transportPlayable(browser, draft.transport)) {
    issues.transport = 'browser';
  }
  if (!issues.transport && draft.transport === 'mjpeg' && mjpegBlocked(draft, caps)) {
    issues.transport = 'mjpeg-4k';
  }
  if (!issues.codec && draft.transport !== 'mjpeg') {
    if (!caps.transports[draft.transport]?.includes(draft.codec)) issues.codec = 'transport';
    else if (draft.codec === 'h264' && h264Blocked(draft, caps))
      issues.codec = h264BlockReason(draft, caps);
    else if (!codecPlayable(browser, draft.transport, draft.codec)) issues.codec = 'browser';
  }
  const identity = identityFromKey(draft.identity);
  if (identity && identityIssue(identity)) issues.identity = 'identity';
  return issues;
}

// Whether a draft plays here: the browser, the transport's codecs and the
// portrait profile accept it (what the settings form checks for these).
export function draftPlayable(draft: VideoDraft, caps: VideoCapabilities, browser: BrowserSupport) {
  const issues = draftIssues(draft, caps, browser);
  return !issues.transport && !issues.codec && !issues.portrait;
}

// The draft that switches to a transport: with the current codec where it
// plays, else (administrators, who set the shared codec) with the other codec,
// else none (the choice is unavailable). A user cannot change the codec:
// applyVideoDraft keeps theirs, so only the current codec is a choice.
export function transportChoice(
  saved: VideoDraft,
  transport: Transport,
  caps: VideoCapabilities,
  browser: BrowserSupport,
  admin: boolean
): VideoDraft | undefined {
  const codecs: Codec[] =
    transport === 'mjpeg' || !admin
      ? [saved.codec]
      : [saved.codec, saved.codec === 'h265' ? 'h264' : 'h265'];
  return codecs
    .map((codec) => ({ ...saved, transport, codec }))
    .find((draft) => draftPlayable(draft, caps, browser));
}

// A resolution: the monitor the computer renders, with the stream rates it
// offers, fastest first. Landscape choices come from the programmable monitor
// profiles, portrait ones from the portrait profiles; with a fixed receiver the
// choice is the current input at the stream rates. The monitor refresh follows
// the chosen rate (monitorTarget), so a resolution and a rate are two choices.
type ResolutionChoice = {
  key: string;
  monitor: number; // the draft's monitor setting; ignored for portrait choices
  portrait: number;
  // The monitor's aspect ratio, of a portrait one as if it lay on its side; ''
  // for a fixed receiver.
  aspect: string;
  width: number;
  height: number;
  rates: number[];
  available: boolean;
  reason?: Reason;
};

function resolutionKey(kind: 'm' | 'p' | 'i', height: number) {
  return `${kind}${height}`;
}

export function resolutionChoices(caps: VideoCapabilities): ResolutionChoice[] {
  if (!caps.monitor.programmable) {
    const { width, height } = caps.input;
    const ceiling = rateLimit(caps.stream.rateTiers, width, height);
    return [
      {
        key: resolutionKey('i', height),
        monitor: caps.monitor.selected,
        portrait: 0,
        aspect: '',
        width,
        height,
        rates: FPS_CHOICES.filter((fps) => fps <= ceiling && fps >= caps.stream.minFps),
        available: true
      }
    ];
  }
  const choices: ResolutionChoice[] = [];
  for (const mode of caps.monitor.modes) {
    if (!modeId(mode)) continue; // Auto stands for one of the sizes listed
    choices.push({
      key: resolutionKey('m', modeId(mode)),
      monitor: modeId(mode),
      portrait: 0,
      aspect: mode.aspect ?? DEFAULT_ASPECT,
      width: mode.width,
      height: mode.height,
      rates: [...mode.rates],
      available: mode.available,
      reason: mode.reason
    });
  }
  for (const profile of caps.monitor.portrait.profiles) {
    choices.push({
      key: resolutionKey('p', profile.resolution),
      monitor: caps.monitor.selected,
      portrait: profile.resolution,
      aspect: profile.aspect ?? DEFAULT_ASPECT,
      ...portraitSize(profile),
      rates: [...(profile.rates ?? [profile.rate])],
      available: profile.available,
      reason: profile.reason
    });
  }
  return choices;
}

// The resolution a draft is in.
export function resolutionOf(draft: VideoDraft, caps: VideoCapabilities) {
  let key: string;
  if (!caps.monitor.programmable) key = resolutionKey('i', caps.input.height);
  else if (draft.portrait) key = resolutionKey('p', draft.portrait);
  else {
    const height = draft.monitor || monitorSize(monitorMode(caps, 0)).height;
    key = resolutionKey('m', height);
  }
  return resolutionChoices(caps).find((c) => c.key === key);
}

// Prefer standard HDMI timings for HD and Full HD. Leave other profiles alone.
export function initialRate(choice: ResolutionChoice, fallback: number) {
  if (
    (choice.key === resolutionKey('m', 720) || choice.key === resolutionKey('m', 1080)) &&
    choice.rates.includes(60)
  )
    return 60;
  return choice.rates[0] ?? fallback;
}

// Keep the current transport and codec where they fit the new resolution.
export function withResolution(
  draft: VideoDraft,
  choice: ResolutionChoice,
  caps: VideoCapabilities
): VideoDraft {
  const next = {
    ...draft,
    fps: initialRate(choice, draft.fps),
    portrait: choice.portrait,
    syncRefresh: undefined
  };
  if (caps.monitor.programmable && !choice.portrait) next.monitor = choice.monitor;
  const profile = choice.portrait ? portraitProfile(caps, choice.portrait) : undefined;
  if (profile) {
    if (!profile.transports.includes(next.transport)) next.transport = 'direct';
    if (next.transport !== 'mjpeg' && !portraitCodecAllowed(next, caps, profile)) {
      next.codec = profile.codecs.includes('h265') ? 'h265' : 'h264';
    }
  }
  if (next.transport !== 'mjpeg' && next.codec === 'h264' && h264Blocked(next, caps))
    next.codec = 'h265';
  return next;
}

// The capabilities as the draft's resolution will see them: the input becomes
// the monitor the draft writes, else stays the current input.
function prospectiveCaps(draft: VideoDraft, caps: VideoCapabilities): VideoCapabilities {
  const choice = resolutionOf(draft, caps);
  return choice
    ? { ...caps, input: { ...caps.input, width: choice.width, height: choice.height } }
    : caps;
}

// The size a draft streams: its resolution (the monitor it writes), else the
// current input, within the stream limit.
export function draftSize(draft: VideoDraft, caps: VideoCapabilities, pro = false) {
  return streamSize(draft, prospectiveCaps(draft, caps), pro);
}

type DraftChange = {
  keys: (keyof VideoDraft)[];
  // The source re-detects the monitor (a short HDMI blackout).
  monitorRewrite: boolean;
  // The page reloads to switch the player.
  reconnect: boolean;
};

// A draft after the saved settings changed under it: what was edited stays, the rest follows.
export function followSaved(draft: VideoDraft, before: VideoDraft, saved: VideoDraft): VideoDraft {
  const edited = (Object.keys(draft) as (keyof VideoDraft)[]).filter((k) => draft[k] !== before[k]);
  return { ...saved, ...Object.fromEntries(edited.map((k) => [k, draft[k]])) };
}

export function draftChanges(
  saved: VideoDraft,
  draft: VideoDraft,
  caps: VideoCapabilities
): DraftChange {
  const keys = (Object.keys(draft) as (keyof VideoDraft)[]).filter((k) => draft[k] !== saved[k]);
  // Never reconcile a kept rate on an unrelated edit.
  const beforeHz = refreshKept(caps) ? caps.monitor.refreshHz : monitorTarget(saved, caps).refresh;
  const after = monitorTarget(draft, caps);
  const monitorRewrite =
    caps.monitor.programmable &&
    (draft.monitor !== saved.monitor ||
      draft.portrait !== saved.portrait ||
      draft.identity !== saved.identity ||
      (caps.monitor.followsStreamRate &&
        (draft.fps !== saved.fps || !!draft.syncRefresh) &&
        (!beforeHz || beforeHz !== after.refresh)));
  const reconnect =
    draft.transport !== saved.transport ||
    (draft.transport !== 'mjpeg' && draft.codec !== saved.codec) ||
    (draft.transport === 'direct' && draft.directPlayback !== saved.directPlayback);
  return { keys, monitorRewrite, reconnect };
}

export type VideoSettingsBody = Record<
  string,
  number | boolean | string | ReturnType<typeof identityRequest>
>;

// The shared part of a draft as a POST /api/vm/video body: changed fields only.
// An administrator's transport choice is also the device transport.
export function settingsRequest(saved: VideoDraft, draft: VideoDraft) {
  const body: VideoSettingsBody = {};
  if (draft.transport !== saved.transport) body.transport = draft.transport;
  if (streamType(draft) !== streamType(saved)) body.type = streamType(draft);
  if (draft.bitRate !== saved.bitRate) body.bitRate = draft.bitRate;
  if (draft.quality !== saved.quality) body.quality = draft.quality;
  if (draft.mjpegChroma !== saved.mjpegChroma) body.mjpegChroma = draft.mjpegChroma;
  if (draft.hevcDirect !== null && draft.hevcDirect !== saved.hevcDirect)
    body.hevcDirect = draft.hevcDirect ? 1 : 0;
  if (draft.height !== saved.height) body.height = draft.height;
  if (draft.fps !== saved.fps || draft.syncRefresh) body.fps = draft.fps;
  // A portrait profile change rewrites the EDID itself; send the switch only
  // when portrait turns on or off, so the EDID is written once.
  if (draft.portrait && draft.portrait !== saved.portrait) body.portraitResolution = draft.portrait;
  if ((draft.portrait !== 0) !== (saved.portrait !== 0)) body.portrait = draft.portrait !== 0;
  if (draft.monitor !== saved.monitor) body.monitor = draft.monitor;
  if (draft.identity !== saved.identity) body.monitorIdentity = identityRequest(draft.identity);
  return body;
}
