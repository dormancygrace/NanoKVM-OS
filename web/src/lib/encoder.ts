type EncoderTransport = 'direct' | 'webrtc';
type EncoderCodec = 'h264' | 'h265';

const CODEC_KEY = 'nano-kvm-video-codec';
let effectiveCodec: EncoderCodec | undefined;
// How this browser plays H.265 over Direct: with WebCodecs, or as ordinary video
// through Media Source Extensions, naming the MP4 sample entry it takes.
export type DirectH265Player = 'webcodecs' | 'hvc1' | 'hev1';
let directH265: Promise<DirectH265Player | null> | undefined;
let knownDirectH265: DirectH265Player | null = null;

// The encoder emits Annex-B H.264 Main with constraint_set1 and H.265 Main Level 5.0.
// The H.264 level here is nominal. The decoder reads the level from the SPS, which depends
// on the frame size, frame rate and bit rate at channel creation. The measured levels
// ranged from 3.1 to 5.1 at 720p and 1080p.
export const DIRECT_H264_CODEC = 'avc1.4D402A';
export const DIRECT_H265_CODEC = 'hev1.1.6.L150.B0';

function getStoredCodec(): EncoderCodec | undefined {
  try {
    const stored = localStorage.getItem(CODEC_KEY);
    return stored === 'h264' || stored === 'h265' ? stored : undefined;
  } catch {
    return undefined;
  }
}

export function getEncoderCodec(): EncoderCodec {
  return effectiveCodec ?? getStoredCodec() ?? 'h264';
}

// The codec of the device's stream, for the pages that show it without a player: what the device
// says (its selection or the running stream), else what this browser would ask for.
export function shownEncoderCodec(
  device?: string,
  h265Supported = true,
  direct = false
): EncoderCodec {
  if (device === 'h264' || device === 'h265') return device;
  if (effectiveCodec) return effectiveCodec;
  if (!h265Supported) return 'h264';
  return getStoredCodec() ?? (direct && playsDirectH265AsVideo() ? 'h264' : 'h265');
}

// Resolve before mounting the video player and codec menu. Automatic fallback
// belongs to this page session, not to the user's persisted manual preference.
export async function initializeEncoderCodec(
  transport: EncoderTransport,
  activeCodec?: EncoderCodec,
  viewerActive = false
): Promise<EncoderCodec> {
  if (activeCodec) {
    // A joining browser follows the existing encoder without overwriting its
    // saved preference or silently reconfiguring other viewers' stream.
    effectiveCodec = activeCodec;
    if (!(await isEncoderCodecSupported(transport, activeCodec))) {
      // Without a running stream the codec is the device's choice (an
      // administrator's selection, or H.265 for a picture H.264 cannot
      // encode), not another viewer's.
      throw new Error(viewerActive ? 'active-codec-unsupported' : 'device-codec-unsupported');
    }
    return activeCodec;
  }
  const stored = getStoredCodec();
  const requested = stored ?? 'h265';
  let supported = await isEncoderCodecSupported(transport, requested);
  // Media Source Extensions buffer more than WebCodecs. When nobody chose
  // H.265, H.264 with its lower delay is the better pick there.
  if (!stored && transport === 'direct' && playsDirectH265AsVideo()) supported = false;
  effectiveCodec = supported ? requested : 'h264';
  return effectiveCodec;
}

export function setEncoderCodec(codec: EncoderCodec) {
  effectiveCodec = codec;
  localStorage.setItem(CODEC_KEY, codec);
}

export function encoderCodecQuery(codec: EncoderCodec) {
  return new URLSearchParams({ codec });
}

export async function isEncoderCodecSupported(
  transport: EncoderTransport,
  codec: EncoderCodec
): Promise<boolean> {
  if (codec === 'h264') return true;

  return transport === 'direct' ? (await findDirectH265()) !== null : supportsWebRTCH265();
}

function findDirectH265() {
  return (directH265 ??= probeDirectH265().then((webcodecs) => {
    knownDirectH265 = webcodecs ? 'webcodecs' : mediaSourceH265();
    return knownDirectH265;
  }));
}

// null until isEncoderCodecSupported('direct', 'h265') answered, and for a
// browser that cannot play it.
export function directH265Player() {
  return knownDirectH265;
}

export function playsDirectH265AsVideo() {
  return knownDirectH265 === 'hvc1' || knownDirectH265 === 'hev1';
}

function mediaSourceH265(): 'hvc1' | 'hev1' | null {
  if (typeof window.MediaSource?.isTypeSupported !== 'function') return null;
  for (const entry of ['hvc1', 'hev1'] as const) {
    if (MediaSource.isTypeSupported(`video/mp4; codecs="${entry}${DIRECT_H265_CODEC.slice(4)}"`))
      return entry;
  }
  return null;
}

async function probeDirectH265() {
  if (!window.VideoDecoder || !window.isSecureContext) return false;

  try {
    let timer: ReturnType<typeof setTimeout> | undefined;
    try {
      return await Promise.race([
        window.VideoDecoder.isConfigSupported({
          codec: DIRECT_H265_CODEC,
          hardwareAcceleration: 'prefer-hardware',
          optimizeForLatency: true
        }).then((support) => support.supported === true),
        new Promise<false>((resolve) => {
          timer = setTimeout(() => resolve(false), 2000);
        })
      ]);
    } finally {
      clearTimeout(timer);
    }
  } catch {
    return false;
  }
}

export function supportsWebRTCH265() {
  if (!window.RTCRtpReceiver?.getCapabilities) return false;

  try {
    return (
      window.RTCRtpReceiver.getCapabilities('video')?.codecs.some(
        ({ mimeType }) => mimeType.toLowerCase() === 'video/h265'
      ) ?? false
    );
  } catch {
    return false;
  }
}
