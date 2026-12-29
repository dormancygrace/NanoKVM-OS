import type { LCDSaverPicture, LCDSaverSettings } from '@/api/vm.ts';

// Draws the LCD's screensavers for the gallery, as the device does
// (soc/ax630c/display/panel_saver.cpp): each picture follows from its settings
// and the time since it began.

export const saverWidth = 320;
export const saverHeight = 172;

const accent = '#45e9a0';
const font = '"Inter Variable", sans-serif';

type Context = CanvasRenderingContext2D;
type Area = { x: number; width: number; top: number; bottom: number };

// There and back between 0 and `range`, one way in `way` ms.
function swing(ms: number, range: number, way: number) {
  const turns = Math.floor(ms / way);
  const part = (ms % way) / way;
  return { at: range * (turns % 2 ? 1 - part : part), turns };
}

const paces = [1.7, 1, 0.6];
const amounts = [45, 90, 160];
const starColours = [
  ...Array<string>(4).fill('255 255 255'),
  '169 203 255',
  '143 186 255',
  '255 224 156',
  '255 181 138'
];
const markColours = [accent, '#56c7ff', '#b79bff', '#ff8fb8', '#ffc857'];

function scatter(value: number) {
  value = Math.imul(value ^ (value >>> 15), 0x2c1b3c6d);
  value = Math.imul(value ^ (value >>> 12), 0x297a2d39);
  return (value ^ (value >>> 15)) >>> 0;
}

function drawStars(context: Context, own: LCDSaverSettings, front: Area | undefined, ms: number) {
  const stars = amounts[own.amount ?? 1];
  const flight = 7000 * paces[own.speed ?? 1];
  for (let i = 0; i < stars; ++i) {
    const age = ms + flight + (flight * i) / stars;
    const seed = scatter(Math.floor(age / flight) * 977 + i * 7919 + 1);
    const gone = (age % flight) / flight;
    const away = 1.02 - gone;
    const x = saverWidth / 2 + (((seed & 0xfff) / 0xfff - 0.5) * 150) / away;
    const y = saverHeight / 2 + ((((seed >>> 12) & 0xfff) / 0xfff - 0.5) * 90) / away;
    let light = Math.min(0.15 + 1.1 * gone, 1);
    if (front) {
      // Hardly any behind the small lines, all of them 20 pixels away.
      const dx = Math.max(Math.abs(x - front.x) - front.width / 2, 0);
      const dy = Math.max(front.top - y, y - front.bottom, 0);
      light *= Math.min(0.12 + Math.hypot(dx, dy) / 20, 1);
    }
    context.fillStyle = `rgb(${starColours[own.colour ? (seed >>> 24) & 7 : 0]} / ${light})`;
    context.beginPath();
    context.arc(x, y, 0.7 + 1.4 * gone * gone, 0, 2 * Math.PI);
    context.fill();
  }
}

function drawLogo(context: Context, own: LCDSaverSettings, ms: number) {
  const pace = paces[own.speed ?? 1];
  const x = swing(ms + 2500, saverWidth - 73, 9100 * pace);
  const y = swing(ms + 1700, saverHeight - 58, 6700 * pace);
  const colour = markColours[own.colour ? (x.turns + y.turns) % markColours.length : 0];
  context.save();
  context.translate(x.at, y.at);
  context.scale(1.1, 1.1);
  context.translate(0, -3);
  context.strokeStyle = colour;
  context.fillStyle = colour;
  context.lineWidth = 10;
  context.lineCap = 'round';
  context.lineJoin = 'round';
  context.stroke(new Path2D('M25 8 5 28 25 48M39 16 59 36 39 56'));
  context.beginPath();
  context.roundRect(26, 26, 12, 12, 3);
  context.fill();
  context.restore();
}

// An address and connections as an example.
const address = '192.168.1.50';
const viewers = '2';
// Lucide's shapes in a box of 24, the SD card in their manner (panel-assets.py).
const icons = {
  hdmi: 'M22 9a1 1 0 0 0-1-1H3a1 1 0 0 0-1 1v4a1 1 0 0 0 1 1h.5a2 2 0 0 1 1.6.8l.3.4A2 2 0 0 0 7 16h10a2 2 0 0 0 1.6-.8l.3-.4a2 2 0 0 1 1.6-.8h.5a1 1 0 0 0 1-1zM8 12h8',
  monitor: 'M4 3h16a2 2 0 0 1 2 2v10a2 2 0 0 1-2 2H4a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2zM8 21h8M12 17v4',
  usb: 'M9 7a1 1 0 1 0 2 0 1 1 0 1 0-2 0M3 20a1 1 0 1 0 2 0 1 1 0 1 0-2 0M4.7 19.3 19 5M21 3l-3 1 2 2ZM9.26 7.68 5 12l2 5M10 14l5 2 3.5-3.5M18 12l1-1 1 1-1 1Z',
  keyboard:
    'M4 4h16a2 2 0 0 1 2 2v12a2 2 0 0 1-2 2H4a2 2 0 0 1-2-2V6a2 2 0 0 1 2-2zM6 8h.01M10 8h.01M14 8h.01M18 8h.01M8 12h.01M12 12h.01M16 12h.01M7 16h10',
  mouse: 'M12 2a7 7 0 0 1 7 7v6a7 7 0 0 1-14 0V9a7 7 0 0 1 7-7zM12 6v4',
  power: 'M12 2v10M18.4 6.6a9 9 0 1 1-12.77.04',
  sd: 'M9 2h8a2 2 0 0 1 2 2v16a2 2 0 0 1-2 2H7a2 2 0 0 1-2-2V6ZM10 7v3M13 7v3M16 7v3',
  ethernet:
    'M19 17a2 2 0 0 0-1.765 1.059l-.47.882A2 2 0 0 1 15 20H9a2 2 0 0 1-1.765-1.059l-.47-.882A2 2 0 0 0 5 17H4a2 2 0 0 1-2-2V6a2 2 0 0 1 2-2h16a2 2 0 0 1 2 2v9a2 2 0 0 1-2 2zM6 8v1M10 8v1M14 8v1M18 8v1',
  wifi: 'M12 20h.01M2 8.82a15 15 0 0 1 20 0M5 12.859a10 10 0 0 1 14 0M8.5 16.429a5 5 0 0 1 7 0',
  bluetooth: 'M7 7l10 10-5 5V2l5 5L7 17',
  globe:
    'M2 12a10 10 0 1 0 20 0 10 10 0 1 0-20 0M12 2a14.5 14.5 0 0 0 0 20 14.5 14.5 0 0 0 0-20M2 12h20'
};
type Icon = keyof typeof icons;
const marks: [keyof LCDSaverSettings, Icon, boolean][] = [
  ['hdmi', 'hdmi', true],
  ['hdmiOut', 'monitor', false],
  ['usb', 'usb', true],
  ['keyboard', 'keyboard', true],
  ['mouse', 'mouse', true],
  ['atx', 'power', false],
  ['sd', 'sd', true],
  ['ethernet', 'ethernet', true],
  ['wifi', 'wifi', true],
  ['bluetooth', 'bluetooth', true],
  ['internet', 'globe', true]
];
const markSize = 18;

function drawIcon(
  context: Context,
  icon: Icon,
  colour: string,
  size: number,
  x: number,
  y: number
) {
  context.save();
  context.translate(x, y);
  context.scale(size / 24, size / 24);
  context.strokeStyle = colour;
  context.lineWidth = 2;
  context.lineCap = 'round';
  context.lineJoin = 'round';
  context.stroke(new Path2D(icons[icon]));
  context.restore();
}

function drawClock(
  context: Context,
  own: LCDSaverSettings,
  now: Date,
  language: string,
  ms: number,
  before?: (area: Area) => void
) {
  const shown = marks.filter(([name]) => own[name]);
  const line = own.address || own.viewers;
  const heights = [own.date && 11, line && 10, shown.length > 0 && markSize].filter(
    (height): height is number => !!height
  );
  const height = heights.reduce((sum, own, i) => sum + own + (i ? 12 : 16), 55);
  let x = saverWidth / 2;
  let top = (saverHeight - height) / 2;
  if (own.shift) {
    x += Math.round(swing(ms + 120000, 60, 240000).at) - 30;
    top = 10 + Math.round(swing(ms + 80000, saverHeight - 20 - height, 170000).at);
  }

  const date = new Intl.DateTimeFormat(language, {
    weekday: 'long',
    day: 'numeric',
    month: 'long'
  }).format(now);
  context.font = `500 13px ${font}`;
  const addressWidth = own.address ? context.measureText(address).width : 0;
  const lineWidth =
    addressWidth +
    (own.viewers ? (own.address ? 14 : 0) + 18 + context.measureText(viewers).width : 0);
  const markStep = Math.min(
    markSize + 14,
    Math.floor((252 - markSize) / Math.max(shown.length - 1, 1))
  );
  const rowWidth = shown.length && markStep * (shown.length - 1) + markSize;
  context.font = `600 15px ${font}`;
  const dateWidth = own.date ? context.measureText(date).width : 0;
  before?.({
    x,
    width: Math.max(dateWidth, lineWidth, rowWidth),
    top: top + 55 + 16,
    bottom: top + height
  });

  // Every digit has a place as wide as the widest of them.
  context.textBaseline = 'alphabetic';
  context.textAlign = 'center';
  context.fillStyle = '#f5f5f5';
  context.font = `600 76px ${font}`;
  const digit = Math.max(...[...'0123456789'].map((each) => context.measureText(each).width));
  const colon = context.measureText(':').width;
  const time = [now.getHours(), now.getMinutes()]
    .map((part) => String(part).padStart(2, '0'))
    .join(':');
  let left = x - (4 * digit + colon) / 2;
  let base = top + 55;
  for (const each of time) {
    const place = each === ':' ? colon : digit;
    context.fillText(each, left + place / 2, base);
    left += place;
  }

  let gap = 16;
  if (own.date) {
    base += gap + 11;
    gap = 12;
    context.fillStyle = '#cfcfcf';
    context.font = `600 15px ${font}`;
    context.fillText(date.charAt(0).toUpperCase() + date.slice(1), x, base);
  }
  if (line) {
    base += gap + 10;
    gap = 12;
    left = x - lineWidth / 2;
    context.textAlign = 'left';
    context.font = `500 13px ${font}`;
    if (own.address) {
      context.fillStyle = '#8c8c8c';
      context.fillText(address, left, base);
      left += addressWidth + 14;
    }
    if (own.viewers) {
      context.strokeStyle = accent;
      context.lineWidth = 1.2;
      context.beginPath();
      context.ellipse(left + 7, base - 4.5, 6, 4, 0, 0, 2 * Math.PI);
      context.moveTo(left + 8.8, base - 4.5);
      context.arc(left + 7, base - 4.5, 1.8, 0, 2 * Math.PI);
      context.stroke();
      context.fillStyle = accent;
      context.fillText(viewers, left + 18, base);
    }
  }
  left = x - rowWidth / 2;
  for (const [, icon, on] of shown) {
    drawIcon(context, icon, on ? accent : '#4a4a4a', markSize, left, base + gap);
    left += markStep;
  }
}

// The usual screen, only darker: what is on it in outline.
function drawStatus(context: Context, now: Date) {
  context.globalAlpha = 0.5;
  context.textBaseline = 'alphabetic';
  context.textAlign = 'left';
  context.fillStyle = '#8c8c8c';
  context.font = `500 11px ${font}`;
  context.fillText('nanokvm', 16, 22);
  context.fillText('ETHERNET', 16, 50);
  context.textAlign = 'right';
  context.fillStyle = '#f5f5f5';
  context.font = `600 34px ${font}`;
  context.fillText(
    `${String(now.getHours()).padStart(2, '0')}:${String(now.getMinutes()).padStart(2, '0')}`,
    saverWidth - 14,
    33
  );
  context.textAlign = 'left';
  context.fillText(address, 16, 86);
  context.font = `500 13px ${font}`;
  context.fillText('1920 × 1080', 16, 113);
  let left = 16;
  for (const icon of ['hdmi', 'usb'] as const) {
    context.fillStyle = accent;
    context.beginPath();
    context.roundRect(left, 130, 38, 30, 7);
    context.fill();
    drawIcon(context, icon, '#04130c', 24, left + 7, 133);
    left += 45;
  }
  context.globalAlpha = 1;
}

export function drawSaver(
  context: Context,
  picture: 'off' | LCDSaverPicture,
  own: LCDSaverSettings,
  language: string,
  ms: number
) {
  const now = new Date();
  context.fillStyle = '#000';
  context.fillRect(0, 0, saverWidth, saverHeight);
  if (picture === 'status') drawStatus(context, now);
  else if (picture === 'clock') drawClock(context, own, now, language, ms);
  else if (picture === 'clock-stars')
    drawClock(context, own, now, language, ms, (area) => drawStars(context, own, area, ms));
  else if (picture === 'logo') drawLogo(context, own, ms);
  else if (picture === 'stars') drawStars(context, own, undefined, ms);
}
