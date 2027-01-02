import type { ControlRegionConfig } from '@/types';
import { ControlRegionMode, InputRegion, OriginalResolution } from '@/types';
import { http } from '@/lib/http.ts';
import { inputLeaseHeaders } from '@/lib/input-lease.ts';
import type { OledLayout } from '@/lib/oled/layout.ts';
import type { ScreenTextResult } from '@/lib/screen-text';
import type { TlsStatus } from '@/lib/tls-certificate';
import type { VideoCapabilities, VideoSettingsBody } from '@/lib/video-model';

// get NanoKVM information
export function getInfo() {
  return http.get<DeviceInfo>('/api/vm/info');
}

// get hardware information ({version, atx})
export function getHardware() {
  return http.get<{ version: string; atx?: boolean }>('/api/vm/hardware');
}

// The ATX switches (System > Device): enabled presses the host's buttons,
// leds reads its LEDs.
export type ATXState = {
  enabled: boolean;
  leds: boolean;
  // The board has known ATX lines.
  available: boolean;
  // The board's default: on for PCIe, off for Cube and Lite.
  default: boolean;
  board: string;
};

export function getATX() {
  return http.get<ATXState>('/api/vm/atx');
}

// One switch per request.
export type ATXChange = { enabled: boolean; leds?: never } | { leds: boolean; enabled?: never };

export function setATX(change: ATXChange) {
  return http.post<{ enabled: boolean; leds: boolean }>('/api/vm/atx', change);
}

export function getDiagnostics() {
  return http.get('/api/vm/diagnostics');
}

export function downloadDiagnosticsReport() {
  return http.request({ method: 'get', url: '/api/vm/diagnostics/report', responseType: 'blob' });
}

// The developer archive takes up to a minute and a half to collect.
export function downloadDevArchive() {
  return http.request({
    method: 'get',
    url: '/api/vm/diagnostics/archive',
    responseType: 'blob',
    timeout: 120000
  });
}

// set gpio value
export function setGpio(type: string, duration: number) {
  const data = {
    type,
    duration
  };
  return http.post('/api/vm/gpio', data, { headers: inputLeaseHeaders() });
}

// Read the text on the screen with the TPU add-on: one recognition takes a
// few seconds, up to 90 on the server. Aborting the request stops it there.
// crop, fractions of the picture, reads only that area (at full size).
// Without a language the server reads in Latin.
export function getScreenText(
  language: string | undefined,
  signal?: AbortSignal,
  crop?: { left: number; top: number; width: number; height: number }
) {
  return http.request<ScreenTextResult>({
    method: 'get',
    url: '/api/vm/screen/text',
    params: {
      ...(language && { lang: language }),
      ...(crop && {
        crop: [crop.left, crop.top, crop.width, crop.height]
          .map((v) => Math.min(1, Math.max(0, v)).toFixed(4))
          .join(',')
      })
    },
    timeout: 100 * 1000,
    signal
  });
}

export type ScreenTextSettings = {
  // Text recognition is on: the toolbar button, MCP and the AI agent read.
  enabled: boolean;
  // The models of at least one language are installed, so it can read.
  installed: boolean;
  // Fixed models included in the OS image cannot be installed or removed.
  bundled?: boolean;
  languages: { name: string; installed: boolean }[];
  // A language change waits or runs on the device: the languages may still
  // change.
  changing: boolean;
};

export function getScreenTextSettings() {
  return http.get<ScreenTextSettings>('/api/vm/screen/text/settings');
}

export function setScreenTextEnabled(enabled: boolean) {
  return http.post<ScreenTextSettings>('/api/vm/screen/text/settings', { enabled });
}

// Downloads or removes the models of a language: a download from the NanoKVM
// add-on repository can take minutes on a slow link. The server gives apk up
// to 30 minutes; the page waits a little longer, so that it usually hears the
// server's answer instead of giving up first. An answer can still be lost
// (a change started in another browser tab runs first, or the connection
// drops), so after a lost answer the page reads the settings until they
// report no language change running.
export function setScreenTextLanguage(language: string, installed: boolean) {
  return http.post<ScreenTextSettings>(
    '/api/vm/screen/text/language',
    { language, installed },
    { timeout: 35 * 60 * 1000 }
  );
}

// update screen arguments
export function getScreen() {
  return http.get<ScreenStatus>('/api/vm/screen');
}

export function updateScreen(type: string, value: number, confirmPowerCycle = false) {
  const data = {
    type,
    value,
    confirmPowerCycle
  };
  return http.post('/api/vm/screen', data);
}

// every video choice this device offers, and why the others are unavailable
export function getVideoCapabilities() {
  return http.get<VideoCapabilities>('/api/vm/video/capabilities');
}

// apply several video settings together; returns the new capabilities
export function applyVideoSettings(settings: VideoSettingsBody, confirmPowerCycle = false) {
  return http.post<VideoCapabilities>('/api/vm/video', { ...settings, confirmPowerCycle });
}

// The watermark drawn into every stream of the HDMI video (the USB camera has
// one of its own, api/camera.ts): blocks, each a PNG placed at x, y
// in thousandths of the free room inside the margin (0 left or top, 500
// centre, 1000 right or bottom). design is the editor's own record.
export type WatermarkState = {
  enabled: boolean;
  margin: number;
  design: string;
  // image: the block's PNG, base64; empty if missing.
  blocks: { x: number; y: number; image: string }[];
  // Blocks are drawn for a refWidth-wide frame, each at most maxWidth x
  // maxHeight, together at most maxArea pixels.
  refWidth: number;
  maxWidth: number;
  maxHeight: number;
  maxArea: number;
  maxBlocks: number;
  // PNG bytes of one block.
  maxBytes: number;
  // Blocks the device could not put on a running output (it tries again).
  missing: number;
};

export function getWatermark() {
  return http.get<WatermarkState>('/api/vm/video/watermark');
}

// A block's image (base64 PNG) replaces its picture; without it the block
// keeps the saved picture of the same index.
export type WatermarkSettings = {
  enabled: boolean;
  margin: number;
  design: string;
  blocks: { x: number; y: number; image?: string }[];
};

export function setWatermark(settings: WatermarkSettings) {
  return http.post<WatermarkState>('/api/vm/video/watermark', settings);
}

// get the device-level absolute mouse input region
export function getInputRegion() {
  return http.get<ControlRegionConfig>('/api/vm/input-region');
}

export function setInputRegionConfig(
  region: InputRegion,
  regions: InputRegion[],
  selectedRegion: string
) {
  return http.post('/api/vm/input-region', {
    mode: 'manual',
    ...region,
    regions,
    selectedRegion,
    selectedResolution: ''
  });
}

export function setControlRegionMode(mode: ControlRegionMode) {
  return http.post('/api/vm/input-region', { mode });
}

export function setOriginalResolutionConfig(
  resolutions: OriginalResolution[],
  selectedResolution: string,
  selectedRegion: string
) {
  return http.post('/api/vm/input-region', {
    mode: 'manual',
    resolutions,
    selectedResolution,
    selectedRegion
  });
}

export function setSelectedOriginalResolution(selectedResolution: string) {
  return http.post('/api/vm/input-region', {
    mode: 'manual',
    selectedResolution,
    selectedRegion: ''
  });
}

export function setManualRegions(
  regions: InputRegion[],
  selectedRegion: string,
  selectedResolution = ''
) {
  return http.post('/api/vm/input-region', {
    mode: 'manual',
    regions,
    selectedRegion,
    selectedResolution
  });
}

export type LCDInputs = { touch: boolean; knob: boolean };
// The LCD's switches and whether the code for the power buttons is set.
export type LCDSettings = LCDInputs & { code: boolean; saver?: LCDSaver };
// The settings of one screensaver; the device sends those the picture has.
// `dim` lowers the backlight to `brightness` per cent, never above the usual
// brightness; `amount` and `speed` go from 0 to 2.
export type LCDSaverSettings = Partial<
  Record<
    | 'dim'
    | 'date'
    | 'address'
    | 'viewers'
    | 'hdmi'
    | 'hdmiOut'
    | 'usb'
    | 'keyboard'
    | 'mouse'
    | 'atx'
    | 'sd'
    | 'ethernet'
    | 'wifi'
    | 'bluetooth'
    | 'internet'
    | 'shift'
    | 'colour',
    boolean
  > &
    Record<'brightness' | 'amount' | 'speed', number>
>;
export type LCDSaverPicture = 'status' | 'clock' | 'clock-stars' | 'logo' | 'stars';
// The LCD's screensaver: `delay` is the seconds without the knob or a finger
// until it starts, `ping` the address that says for the clocks whether there is
// internet.
export type LCDSaver = {
  picture: 'off' | LCDSaverPicture;
  delay: number;
  ping: string;
  pictures: Record<LCDSaverPicture, LCDSaverSettings>;
};

// The settings of `pictures` that are left out stay as they are.
export function setLCDSaver(
  saver: Pick<LCDSaver, 'picture' | 'delay'> & {
    ping?: string;
    pictures?: Partial<LCDSaver['pictures']>;
  }
) {
  return http.post('/api/vm/lcd/saver', saver);
}

export function setLCDInput(input: keyof LCDInputs, enabled: boolean) {
  return http.post('/api/vm/lcd/input', { input, enabled });
}

// Four digits, or '' to remove the code.
export function setLCDCode(code: string) {
  return http.post('/api/vm/lcd/code', { code });
}

export function getOLED() {
  return http.get<{ exist: boolean; sleep: number; lcd?: LCDSettings }>('/api/vm/oled');
}

// set OLED configuration
export function setOLED(sleep: number) {
  return http.post('/api/vm/oled', { sleep });
}

// The OLED main page: the panel (empty without an OLED), its built-in
// layout and the saved one, if any.
export function getOLEDLayout() {
  return http.get<{ panel: string; builtIn: OledLayout | null; saved: OledLayout | null }>(
    '/api/vm/oled/layout'
  );
}

export function setOLEDLayout(layout: OledLayout) {
  return http.post('/api/vm/oled/layout', { layout });
}

// Back to the built-in layout.
export function deleteOLEDLayout() {
  return http.delete('/api/vm/oled/layout');
}

// Shown on the panel for 15 s: send it again to keep it there.
export function setOLEDPreview(layout: OledLayout) {
  return http.post('/api/vm/oled/preview', { layout });
}

export function deleteOLEDPreview() {
  return http.delete('/api/vm/oled/preview');
}

// reset HDMI
export function resetHdmi() {
  return http.post('/api/vm/hdmi/reset');
}

// get HDMI state
export function getHdmiState() {
  return http.get<{
    viewerCount: number;
    enabled: boolean;
    signal: boolean;
    idleTimeout: number;
    // The receiver has no power while the capture is off or stopped. Older servers omit it.
    receiverSleeps?: boolean;
    // The HDMI output is on. Omitted without one that can be switched and by older servers.
    output?: boolean;
  }>('/api/vm/hdmi');
}

// switch the HDMI output; takes some seconds, and the computer gets its monitor back some seconds after the answer
export function setHdmiOutput(enabled: boolean) {
  return http.post('/api/vm/hdmi/output', { enabled });
}

// enable HDMI
function enableHdmi() {
  return http.post('/api/vm/hdmi/enable');
}

// disable HDMI
function disableHdmi() {
  return http.post('/api/vm/hdmi/disable');
}

// set HDMI state
export function setHdmiState(enabled: boolean) {
  if (enabled) {
    return enableHdmi();
  }
  return disableHdmi();
}

// HDMI audio (the Pro): whether listening to it is offered
export function setHdmiAudio(enabled: boolean) {
  return http.post(enabled ? '/api/vm/hdmi-audio/enable' : '/api/vm/hdmi-audio/disable');
}

// set HDMI idle timeout in minutes
export function setHdmiIdleTimeout(minutes: number) {
  return http.post('/api/vm/hdmi/timeout', { minutes });
}

// get SSH state; passwordRequired: root still has a default password
export function getSSHState() {
  return http.get<{ enabled: boolean; rescue: boolean; passwordRequired: boolean }>('/api/vm/ssh');
}

export function getSSHPort() {
  return http.get<{ port: number }>('/api/vm/ssh/port');
}

export function setSSHPort(port: number) {
  return http.post('/api/vm/ssh/port', { port });
}

// enable SSH; without a password root keeps its own
export function enableSSH(password = '') {
  return http.post('/api/vm/ssh/enable', password ? { password, passwordEncoding: 'plain' } : {}, {
    sensitive: true
  });
}

// disable SSH
export function disableSSH() {
  return http.post('/api/vm/ssh/disable');
}

// When the jiggler moves the mouse: after `interval` seconds without input, and
// with `limited` only on these days (0 is Sunday) between two times ("HH:MM").
export type JigglerSchedule = {
  interval: number;
  limited: boolean;
  days: number[];
  from: string;
  to: string;
};

// get mouse jiggler
export function getMouseJiggler() {
  return http.get<{
    enabled: boolean;
    mode: 'absolute' | 'relative';
    schedule: JigglerSchedule;
  }>('/api/vm/mouse-jiggler');
}

export function setMouseJigglerSchedule(schedule: JigglerSchedule) {
  return http.post('/api/vm/mouse-jiggler/schedule', schedule);
}

// set mouse jiggler
export function setMouseJiggler(enabled: boolean, mode: string) {
  // Matches the server route exactly; the slash-less form relied on a redirect.
  return http.post('/api/vm/mouse-jiggler/', { enabled, mode });
}

// get Hostname
export function getHostname() {
  return http.get<{ hostname: string }>('/api/vm/hostname');
}

// set Hostname
export function setHostname(hostname: string) {
  return http.post('/api/vm/hostname', { hostname });
}

// get WebTitle
export type ScreenPreview = {
  state: 'ok' | 'disabled' | 'no-signal' | 'unavailable';
  // with ok: the picture, a JPEG of at most 640 x 360
  picture?: Blob;
};

// A small still picture of the host screen; it starts no video session.
// Asked as a picture rather than as JSON: with one, the answer is the JPEG
// itself; without (the capture is off, no signal), it is JSON that says so.
// undefined when the request was refused.
export async function getScreenPreview(): Promise<ScreenPreview | undefined> {
  const answer = await http.request({
    url: '/api/vm/screen/preview',
    responseType: 'blob',
    headers: { Accept: 'image/jpeg, application/json;q=0.9' }
  });
  if (answer.type.startsWith('image/')) return { state: 'ok', picture: answer };
  const body = JSON.parse(await answer.text()) as {
    code: number;
    data?: { state: ScreenPreview['state']; jpeg?: unknown };
  };
  if (body.code !== 0 || !body.data) return undefined;
  if (body.data.state !== 'ok') return { state: body.data.state };
  // A server from before the picture travelled as bytes (this web package can
  // be installed next to one) answers "ok" in JSON, with the JPEG as base64.
  try {
    if (typeof body.data.jpeg !== 'string' || !body.data.jpeg) return { state: 'unavailable' };
    const bytes = Uint8Array.from(atob(body.data.jpeg), (c) => c.charCodeAt(0));
    return { state: 'ok', picture: new Blob([bytes], { type: 'image/jpeg' }) };
  } catch {
    return { state: 'unavailable' };
  }
}

export function getWebTitle() {
  return http.get<{ title: string }>('/api/vm/web-title');
}

// set WebTitle
export function setWebTitle(title: string) {
  return http.post('/api/vm/web-title', { title });
}

// get mDNS state
export function getMdnsState() {
  return http.get<{ enabled: boolean }>('/api/vm/mdns');
}

// enable mDNS
export function enableMdns() {
  return http.post('/api/vm/mdns/enable');
}

// disable mDNS
export function disableMdns() {
  return http.post('/api/vm/mdns/disable');
}

export type BluetoothState = {
  available: boolean;
  enabled: boolean;
  loaded: boolean;
  version: string;
};

// get Bluetooth state and version
export function getBluetoothState() {
  return http.get<BluetoothState>('/api/vm/bluetooth');
}

// load Bluetooth now and at every boot
export function enableBluetooth() {
  return http.post('/api/vm/bluetooth/enable');
}

// unload Bluetooth and keep it off at boot
export function disableBluetooth() {
  return http.post('/api/vm/bluetooth/disable');
}

// enable / disable TLS
export function setTLS(enabled: boolean) {
  return http.post<{ token: string; port: number; expiresIn: number }>('/api/vm/tls', { enabled });
}

export function cancelTLSChange() {
  return http.post('/api/vm/tls/cancel');
}

// HTTPS and certificate status
export function getTLS() {
  return http.get<TlsStatus>('/api/vm/tls');
}

export type WebPorts = { http: number; https: number };
export type WebPortApply = { restart?: boolean; port?: number; challenge?: string };

export function getWebPorts() {
  return http.get<WebPorts & { tls: boolean }>('/api/vm/web-ports');
}

export function setWebPorts(ports: WebPorts) {
  return http.post<WebPortApply>('/api/vm/web-ports', ports);
}

export function confirmWebPorts(proof: string) {
  return http.post<WebPortApply>('/api/vm/web-ports/confirm', { proof });
}

// install a custom certificate: form field "cert" (PEM, chain and key
// allowed in one text) and optionally "key"
export function uploadTLSCertificate(formData: FormData) {
  return http.request({
    url: '/api/vm/tls/certificate',
    method: 'post',
    headers: {
      'Content-Type': 'multipart/form-data'
    },
    data: formData,
    sensitive: true
  });
}

// back to the generated certificate
export function deleteTLSCertificate() {
  return http.post('/api/vm/tls/certificate/delete');
}

// serve the certificate pair as it is on disk now
export function reloadTLS() {
  return http.post('/api/vm/tls/reload');
}

// reboot
export function reboot() {
  return http.post('/api/vm/system/reboot');
}

export type MemorySwap = {
  enabled: boolean;
  available: boolean;
  sizeMiB: number;
  usedBytes: number;
  priority: number;
  memoryBytes?: number;
  compressedBytes?: number;
  originalBytes?: number;
  algorithm?: string;
  auto?: boolean;
  autoMiB?: number;
};

export type MemoryStatus = {
  // The booted video memory. shared: one reusable region for every resolution
  // that Linux uses while video does not; false only until a device updated
  // from a fixed carveout restarts.
  videoMemory: {
    sizeMiB: number;
    shared: boolean;
  };
  totalBytes: number;
  availableBytes: number;
  usedBytes: number;
  cachedBytes: number;
  swapTotalBytes: number;
  swapUsedBytes: number;
  videoBytes: number;
  zram: MemorySwap;
  sd: MemorySwap;
};

export function getMemoryStatus() {
  return http.get<MemoryStatus>('/api/vm/memory/status');
}

export function setMemorySwap(kind: 'zram' | 'sd', enabled: boolean, sizeMiB: number) {
  return http.post<MemoryStatus>('/api/vm/memory/swap', { kind, enabled, sizeMiB });
}

export function getCPUFrequency() {
  return http.get<CPUFrequency>('/api/vm/cpu-frequency');
}
export function setCPUFrequency(target: number, applyAtBoot: boolean) {
  return http.post('/api/vm/cpu-frequency', { target, applyAtBoot });
}

export type SSHKey = { fingerprint: string; type: string; comment: string };

export type SSHKeySettings = { keys: SSHKey[]; unsupported: number; keysOnly: boolean };

export function getSSHKeys() {
  return http.get<SSHKeySettings>('/api/vm/ssh/keys');
}

export function setSSHKeysOnly(enabled: boolean) {
  return http.post('/api/vm/ssh/keys/only', { enabled });
}

export function removeSSHKey(fingerprint: string, password: string) {
  return http.post('/api/vm/ssh/keys/remove', { fingerprint, password }, { sensitive: true });
}

export function importSSHKeys(keys: string, password: string) {
  return http.post('/api/vm/ssh/keys/import', { keys, password }, { sensitive: true });
}

type DeviceInfo = {
  ips: { type: string; addr: string }[];
  mdns: string;
  application: string;
  deviceKey: string;
  model?: string;
};

export type ScreenStatus = {
  width: number;
  height: number;
  fps: number;
  quality: number;
  // The H.264/H.265 ceiling, kbit/s; under Auto the most the device sends.
  bitRate: number;
  // The bit rate is Auto: it steps down while the viewers' connections cannot carry it (older servers: absent).
  bitRateAuto?: boolean;
  // The device codec: the selected one, else the running stream's; '' with neither (older servers: absent).
  codec?: 'h264' | 'h265' | '';
  // The device transport (older servers: absent).
  transport?: string;
  mjpegChroma: number;
  mjpegChromaActive: number;
  mjpegChromaFallback: string;
  // The straight-from-capture setting (both codecs) and the codecs it applies to.
  hevcDirect: number;
  hevcDirectSupported: boolean;
  viDirectH264Supported?: boolean;
  monitor: number;
  portrait: boolean;
  portraitResolution: number;
  // 0 without a signal.
  inputWidth: number;
  inputHeight: number;
  // The encoded sizes: 0 while the stream does not run.
  outputWidth: number;
  outputHeight: number;
  mjpegOutputWidth: number;
  mjpegOutputHeight: number;
  videoOutputWidth: number;
  videoOutputHeight: number;
  effectiveFps: number;
  // The main stream: H.264/H.265 while it runs, else MJPEG.
  measuredFps: number;
  // The MJPEG stream alone (older servers: absent).
  mjpegMeasuredFps?: number;
  measuredKbps: number;
  // The bit rate the stream is held to below bitRate while every viewer lags, kbit/s; 0 when it uses bitRate (older
  // servers: absent).
  bitRateCap?: number;
  // Where the H.264/H.265 encoder takes its frames (kvm_mmf.hpp): 0 no video
  // encoder, 1 straight from capture, 2-8 through VPSS and why (older
  // servers: absent).
  videoPath?: number;
  // Device-wide MJPEG frame detection, saved by the server.
  frameDetect: boolean;
};
type CPUFrequency = {
  supported: boolean;
  throttled?: boolean;
  running: number;
  target: number;
  options: number[];
  applyAtBoot?: boolean;
  bootFallback?: boolean;
};
