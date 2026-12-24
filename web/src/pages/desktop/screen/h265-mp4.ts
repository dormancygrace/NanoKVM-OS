import { h265PictureSize } from './visible-rect.ts';

// Wraps the device's H.265 stream (Annex B) into fragmented MP4 for Media
// Source Extensions: an initialization segment with the parameter sets, then
// one fragment per picture. The stream has one video track, 4:2:0 and 8 bits,
// and no reordered pictures.

const timescale = 1_000_000;
// A picture is shown until the next one, whose time is not known yet: it gets
// the time that passed before it. Every picture starts where the one before
// ended, so the buffer never has a gap that would stop the video.
const firstDurationUs = 16_667;
const minDurationUs = 2_000;
const maxDurationUs = 200_000;

const VPS = 32;
const SPS = 33;
const PPS = 34;

export function splitAnnexB(data: Uint8Array): Uint8Array[] {
  const units: Uint8Array[] = [];
  let start = -1;
  for (let i = 0; i + 2 < data.length; i++) {
    if (data[i] !== 0 || data[i + 1] !== 0 || data[i + 2] !== 1) continue;
    if (start >= 0) units.push(data.subarray(start, trimZeros(data, start, i)));
    start = i + 3;
    i += 2;
  }
  if (start >= 0) units.push(data.subarray(start, trimZeros(data, start, data.length)));
  return units.filter((unit) => unit.length > 2);
}

// A NAL unit never ends in a zero byte: those belong to the next start code.
function trimZeros(data: Uint8Array, start: number, end: number) {
  while (end > start && data[end - 1] === 0) end--;
  return end;
}

const unitType = (unit: Uint8Array) => (unit[0] >> 1) & 0x3f;

// The first count bytes of a NAL unit without its emulation prevention bytes.
function payload(unit: Uint8Array, count: number) {
  const bytes: number[] = [];
  for (let i = 0, zeros = 0; i < unit.length && bytes.length < count; i++) {
    if (zeros >= 2 && unit[i] === 3) {
      zeros = 0;
      continue;
    }
    zeros = unit[i] === 0 ? zeros + 1 : 0;
    bytes.push(unit[i]);
  }
  return bytes;
}

type ParameterSets = { vps: Uint8Array; sps: Uint8Array; pps: Uint8Array };

// The profile, tier and level of the sequence parameter set: its two header
// bytes, one byte with the number of sub-layers, then these twelve.
function profileOf(sps: Uint8Array) {
  const bytes = payload(sps, 15);
  if (bytes.length < 15) return null;
  return { layers: bytes[2], profile: bytes.slice(3) };
}

// The codec string of ISO/IEC 14496-15, annex E.
export function h265CodecString(sps: Uint8Array, box: 'hvc1' | 'hev1' = 'hvc1'): string | null {
  const parsed = profileOf(sps);
  if (!parsed) return null;
  const p = parsed.profile;
  const space = ['', 'A', 'B', 'C'][p[0] >> 6];
  const compatibility = ((p[1] << 24) | (p[2] << 16) | (p[3] << 8) | p[4]) >>> 0;
  let reversed = 0;
  for (let i = 0; i < 32; i++) if (compatibility & (1 << i)) reversed += 2 ** (31 - i);
  const constraints = p.slice(5, 11);
  while (constraints.length && constraints[constraints.length - 1] === 0) constraints.pop();
  return [
    box,
    `${space}${p[0] & 31}`,
    reversed.toString(16).toUpperCase(),
    `${p[0] & 32 ? 'H' : 'L'}${p[11]}`,
    ...constraints.map((byte) => byte.toString(16).toUpperCase())
  ].join('.');
}

type Part = Uint8Array | number[];

const u16 = (value: number) => [(value >> 8) & 255, value & 255];
const u32 = (value: number) => [
  (value >>> 24) & 255,
  (value >>> 16) & 255,
  (value >>> 8) & 255,
  value & 255
];
const u64 = (value: number) => [...u32(Math.floor(value / 2 ** 32)), ...u32(value % 2 ** 32)];
const zeros = (count: number) => new Array<number>(count).fill(0);

function join(parts: Part[]) {
  const out = new Uint8Array(parts.reduce((sum, part) => sum + part.length, 0));
  let at = 0;
  for (const part of parts) {
    out.set(part, at);
    at += part.length;
  }
  return out;
}

function box(name: string, ...parts: Part[]) {
  const size = parts.reduce((sum, part) => sum + part.length, 8);
  return join([u32(size), Array.from(name, (c) => c.charCodeAt(0)), ...parts]);
}

const matrix = [0x10000, 0, 0, 0, 0x10000, 0, 0, 0, 0x40000000].flatMap(u32);

function initSegment(
  { vps, sps, pps }: ParameterSets,
  size: { width: number; height: number },
  sampleEntry: 'hvc1' | 'hev1'
) {
  const { layers, profile } = profileOf(sps)!;
  const array = (type: number, unit: Uint8Array): Part[] => [
    [0x80 | type, ...u16(1), ...u16(unit.length)],
    unit
  ];
  const hvcC = box(
    'hvcC',
    [1, ...profile],
    // No minimum segmentation, unknown parallelism, 4:2:0, 8 and 8 bits, no
    // average rate; then the sub-layers and four-byte unit lengths.
    [0xf0, 0, 0xfc, 0xfc | 1, 0xf8, 0xf8, 0, 0],
    [((((layers >> 1) & 7) + 1) << 3) | ((layers & 1) << 2) | 3],
    [3],
    ...array(VPS, vps),
    ...array(SPS, sps),
    ...array(PPS, pps)
  );
  const entry = box(
    sampleEntry,
    [...zeros(6), 0, 1, ...zeros(16), ...u16(size.width), ...u16(size.height)],
    [...u32(0x480000), ...u32(0x480000), ...zeros(4), 0, 1, ...zeros(32), 0, 0x18, 0xff, 0xff],
    hvcC
  );
  const table = (name: string) => box(name, zeros(8));
  return join([
    box(
      'ftyp',
      [...'iso5'].map((c) => c.charCodeAt(0)),
      zeros(4),
      [...'iso5iso6mp41'].map((c) => c.charCodeAt(0))
    ),
    box(
      'moov',
      box(
        'mvhd',
        zeros(12),
        u32(timescale),
        zeros(4),
        u32(0x10000),
        [1, 0],
        zeros(10),
        matrix,
        zeros(24),
        u32(2)
      ),
      box(
        'trak',
        box(
          'tkhd',
          [0, 0, 0, 3],
          zeros(8),
          u32(1),
          zeros(8),
          zeros(16),
          matrix,
          u32(size.width * 65536),
          u32(size.height * 65536)
        ),
        box(
          'mdia',
          box('mdhd', zeros(12), u32(timescale), zeros(4), [0x55, 0xc4, 0, 0]),
          box(
            'hdlr',
            zeros(8),
            [...'vide'].map((c) => c.charCodeAt(0)),
            zeros(13)
          ),
          box(
            'minf',
            box('vmhd', [0, 0, 0, 1], zeros(8)),
            box('dinf', box('dref', zeros(4), u32(1), box('url ', [0, 0, 0, 1]))),
            box(
              'stbl',
              box('stsd', zeros(4), u32(1), entry),
              table('stts'),
              table('stsc'),
              box('stsz', zeros(12)),
              table('stco')
            )
          )
        )
      ),
      box('mvex', box('trex', zeros(4), u32(1), u32(1), zeros(12)))
    )
  ]);
}

function mediaSegment(
  sequence: number,
  start: number,
  duration: number,
  key: boolean,
  units: Uint8Array[]
) {
  const size = units.reduce((sum, unit) => sum + 4 + unit.length, 0);
  // Key pictures depend on nothing; the others do and are no sync samples.
  const flags = key ? 0x02000000 : 0x01010000;
  const moof = (dataOffset: number) =>
    box(
      'moof',
      box('mfhd', zeros(4), u32(sequence)),
      box(
        'traf',
        box('tfhd', [0, 2, 0, 0], u32(1)),
        box('tfdt', [1, 0, 0, 0], u64(start)),
        // Data offset, then duration, size and flags of the one sample.
        box('trun', [0, 0, 7, 1], u32(1), u32(dataOffset), u32(duration), u32(size), u32(flags))
      )
    );
  const header = moof(moof(0).length + 8);
  return join([
    header,
    u32(size + 8),
    [0x6d, 0x64, 0x61, 0x74], // mdat
    ...units.flatMap((unit) => [u32(unit.length), unit])
  ]);
}

export type MuxedPicture = {
  // With the first picture, and with every one that changes the parameters.
  init?: { mime: string; width: number; height: number; data: Uint8Array };
  data: Uint8Array;
  key: boolean;
  // Seconds on the timeline of the buffer.
  start: number;
  end: number;
};

const same = (a: Uint8Array | undefined, b: Uint8Array) =>
  a !== undefined && a.length === b.length && a.every((byte, i) => byte === b[i]);

export class H265Muxer {
  private sets: ParameterSets | null = null;
  private sequence = 0;
  private at = 0;
  private previous: number | null = null;
  private duration = firstDurationUs;
  private readonly sampleEntry: 'hvc1' | 'hev1';

  constructor(sampleEntry: 'hvc1' | 'hev1' = 'hvc1') {
    this.sampleEntry = sampleEntry;
  }

  // One access unit; null when nothing before it says how to decode it.
  push(key: boolean, timestampUs: number, data: Uint8Array): MuxedPicture | null {
    const pictures: Uint8Array[] = [];
    const found: Partial<ParameterSets> = {};
    for (const unit of splitAnnexB(data)) {
      const type = unitType(unit);
      if (type === VPS) found.vps = unit;
      else if (type === SPS) found.sps = unit;
      else if (type === PPS) found.pps = unit;
      else pictures.push(unit);
    }
    let init: MuxedPicture['init'];
    if (key && found.vps && found.sps && found.pps) {
      const sets = { vps: found.vps, sps: found.sps, pps: found.pps };
      if (
        !same(this.sets?.vps, sets.vps) ||
        !same(this.sets?.sps, sets.sps) ||
        !same(this.sets?.pps, sets.pps)
      ) {
        const size = h265PictureSize(data);
        const codec = h265CodecString(sets.sps, this.sampleEntry);
        if (!size || !codec) return null;
        // The parts of data are borrowed; the parameter sets are kept.
        this.sets = { vps: sets.vps.slice(), sps: sets.sps.slice(), pps: sets.pps.slice() };
        init = {
          mime: `video/mp4; codecs="${codec}"`,
          ...size,
          data: initSegment(this.sets, size, this.sampleEntry)
        };
      }
    }
    if (!this.sets || pictures.length === 0) return null;
    if (this.previous !== null && timestampUs > this.previous)
      this.duration = Math.min(
        maxDurationUs,
        Math.max(minDurationUs, Math.round(timestampUs - this.previous))
      );
    this.previous = timestampUs;
    const start = this.at;
    this.at += this.duration;
    return {
      init,
      data: mediaSegment(++this.sequence, start, this.duration, key, pictures),
      key,
      start: start / timescale,
      end: this.at / timescale
    };
  }
}
