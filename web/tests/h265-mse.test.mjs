import assert from 'node:assert/strict';
import test from 'node:test';

import { h265CodecString, H265Muxer, splitAnnexB } from '../src/pages/desktop/screen/h265-mp4.ts';
import { LiveEdge } from '../src/pages/desktop/screen/live-edge.ts';

const hex = (text) => Uint8Array.from(text.match(/../g), (byte) => parseInt(byte, 16));
// The parameter sets of a 1280x720 stream, Main profile, level 3.1.
const vps = hex('40010c01ffff01600000030090000003000003005dba0240');
const sps = hex(
  '42010101600000030090000003000003005da00280802d165ba4a4c2f0168080000003008000000f04'
);
const pps = hex('4401c073c189');
const idr = hex('26010102030405');
const delta = hex('02010a0b0c0d');
const code = hex('00000001');
const unit = (...parts) => Uint8Array.from(parts.flatMap((part) => [...code, ...part]));
const text = (data) => new TextDecoder('latin1').decode(data);
const u32 = (data, at) => new DataView(data.buffer, data.byteOffset).getUint32(at);

test('Annex B is split at both start codes, without the zeros before them', () => {
  const units = splitAnnexB(hex('000000014001aa00000001420100bb0000014401cc'));
  assert.deepEqual(
    units.map((part) => [...part]),
    [
      [0x40, 1, 0xaa],
      [0x42, 1, 0, 0xbb],
      [0x44, 1, 0xcc]
    ]
  );
});

test('the codec string comes from the sequence parameter set', () => {
  assert.equal(h265CodecString(sps), 'hvc1.1.6.L93.90');
  assert.equal(h265CodecString(sps, 'hev1'), 'hev1.1.6.L93.90');
  assert.equal(h265CodecString(hex('4201')), null);
});

test('pictures become fragments that follow each other without a gap', () => {
  const muxer = new H265Muxer();
  assert.equal(muxer.push(false, 0, unit(delta)), null, 'nothing before a key frame');
  const first = muxer.push(true, 1_000_000, unit(vps, sps, pps, idr));
  assert.equal(first.init.mime, 'video/mp4; codecs="hvc1.1.6.L93.90"');
  assert.deepEqual([first.init.width, first.init.height], [1280, 720]);
  assert.match(text(first.init.data), /ftyp.*moov.*hvc1.*hvcC.*trex/s);
  assert.equal(first.start, 0);
  // The parameter sets are in the initialization segment alone.
  assert.ok(!text(first.data).includes(text(sps)));
  const second = muxer.push(false, 1_040_000, unit(delta));
  assert.equal(second.init, undefined);
  assert.equal(second.start, first.end);
  assert.equal(second.end - second.start, 0.04);
  // The sample: a length, then the unit; the offset in the fragment points at it.
  const at = u32(second.data, text(second.data).indexOf('trun') + 12);
  assert.equal(u32(second.data, at), delta.length);
  assert.deepEqual([...second.data.subarray(at + 4)], [...delta]);
  // The same parameters again need no new initialization segment; others do.
  assert.equal(muxer.push(true, 1_080_000, unit(vps, sps, pps, idr)).init, undefined);
  const changed = muxer.push(true, 1_120_000, unit(vps, sps, hex('4401c073c18a'), idr));
  assert.ok(changed.init);
});

test('playback speeds up when it falls behind and jumps to a key frame', () => {
  const edge = new LiveEdge();
  edge.key(0);
  const at60 = 1 / 60;
  assert.deepEqual(edge.follow(1, 1.1, at60, 0), { rate: 1 });
  assert.equal(edge.follow(1, 1.15, at60, 0).rate, 1.05);
  assert.equal(edge.follow(1, 1.1, at60, 0).rate, 1.05, 'until the lag is really down');
  assert.equal(edge.follow(1, 1.05, at60, 0).rate, 1);
  // At 15 pictures a second four of them are 267 ms.
  assert.equal(edge.follow(1, 1.25, 1 / 15, 0).rate, 1);
  // Far behind: asks for a key frame once, then jumps to it.
  assert.equal(edge.follow(1, 2, at60, 1000).requestKeyframe, true);
  assert.equal(edge.follow(1, 2.1, at60, 1100).requestKeyframe, undefined);
  edge.key(2.2);
  assert.deepEqual(edge.follow(1.1, 2.25, at60, 1200), { rate: 1, seekTo: 2.2 });
});

test('only whole groups of pictures leave the buffer', () => {
  const edge = new LiveEdge();
  for (const start of [0, 10, 20]) edge.key(start);
  assert.equal(edge.trim(9, 0), null);
  assert.equal(edge.trim(11, 0), null, 'the last seconds stay');
  assert.equal(edge.trim(12.5, 0), 10);
  assert.equal(edge.trim(13, 10), null, 'already gone');
});
