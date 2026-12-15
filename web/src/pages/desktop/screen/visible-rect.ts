type FrameGeometry = {
  codedWidth?: number;
  codedHeight?: number;
  visibleRect?: { x: number; y: number; width: number; height: number } | null;
};

type PictureSize = { width: number; height: number };

// VideoDecoder.configure() gets no coded size, so Chromium starts from a guess
// of 1280x720. Chrome replaces it with the size in the stream. Edge's hardware
// HEVC decoder keeps it as the visible rectangle of every frame: a 1920x1080
// picture is drawn as its top-left 1280x720. fullVisibleRect returns the
// rectangle to draw the frame with, or null when the frame's own is right.
// picture is the size from the stream (h265PictureSize); without it only the
// case halvedVisibleRect recognizes is corrected.
export function fullVisibleRect(frame: FrameGeometry, picture: PictureSize | null) {
  if (!picture) return halvedVisibleRect(frame);
  const rect = frame.visibleRect;
  const { codedWidth, codedHeight } = frame;
  if (!rect || !codedWidth || !codedHeight) return null;
  if (picture.width > codedWidth || picture.height > codedHeight) return null;
  if (
    rect.x === 0 &&
    rect.y === 0 &&
    rect.width === picture.width &&
    rect.height === picture.height
  )
    return null;
  return { x: 0, y: 0, width: picture.width, height: picture.height };
}

// The 1280x720 guess on a 2560x1440 picture: a visible rectangle of exactly
// half the coded size in each direction, at the origin. halvedVisibleRect
// returns the doubled rectangle for that case and null for any other frame. A
// real crop removes less than one 16-pixel macroblock of padding, so a doubled
// rectangle that is more than that short of the coded size is not this case.
function halvedVisibleRect(frame: FrameGeometry) {
  const rect = frame.visibleRect;
  const { codedWidth, codedHeight } = frame;
  if (!rect || !codedWidth || !codedHeight || rect.x !== 0 || rect.y !== 0) return null;
  const width = rect.width * 2;
  const height = rect.height * 2;
  if (width > codedWidth || height > codedHeight) return null;
  if (codedWidth - width >= 16 || codedHeight - height >= 16) return null;
  return { x: 0, y: 0, width, height };
}

// Bits of a NAL unit's payload, most significant first, without the emulation
// prevention bytes (the 03 of 00 00 03). Reading past the end throws.
class Bits {
  private position = 0;
  private readonly bytes: number[] = [];

  constructor(data: Uint8Array, start: number, end: number) {
    for (let i = start, zeros = 0; i < end; i++) {
      if (zeros >= 2 && data[i] === 3) {
        zeros = 0;
        continue;
      }
      zeros = data[i] === 0 ? zeros + 1 : 0;
      this.bytes.push(data[i]);
    }
  }

  u(count: number) {
    let value = 0;
    for (let i = 0; i < count; i++, this.position++) {
      if (this.position >> 3 >= this.bytes.length) throw new RangeError('end of the NAL unit');
      value = value * 2 + ((this.bytes[this.position >> 3] >> (7 - (this.position & 7))) & 1);
    }
    return value;
  }

  skip(count: number) {
    this.position += count;
  }

  // Exp-Golomb, ue(v).
  ue() {
    let zeros = 0;
    while (this.u(1) === 0) {
      if (++zeros > 31) throw new RangeError('Exp-Golomb code too long');
    }
    return 2 ** zeros - 1 + this.u(zeros);
  }
}

// The picture size a H.265 key frame carries (Annex B): the luma size of its
// sequence parameter set less the conformance window (ITU-T H.265, 7.3.2.2).
// null without a complete SPS before the first slice, and for a window that
// crops the left or top edge, which the encoder does not produce.
export function h265PictureSize(data: Uint8Array): PictureSize | null {
  const sequenceParameterSet = 33;
  for (let i = 0; i + 4 < data.length; i++) {
    if (data[i] !== 0 || data[i + 1] !== 0 || data[i + 2] !== 1) continue;
    const type = (data[i + 3] >> 1) & 0x3f;
    if (type < 32) return null; // a slice: the parameter sets come before it
    if (type !== sequenceParameterSet) continue;
    let end = i + 5;
    while (end < data.length && !(data[end] === 0 && data[end + 1] === 0 && data[end + 2] <= 1))
      end++;
    try {
      const bits = new Bits(data, i + 5, end);
      bits.skip(4); // sps_video_parameter_set_id
      const subLayers = bits.u(3);
      bits.skip(1 + 96); // temporal ID nesting; the general profile, tier and level
      const present: number[] = [];
      for (let layer = 0; layer < subLayers; layer++) present.push(bits.u(2));
      if (subLayers > 0) bits.skip(2 * (8 - subLayers));
      for (const flags of present) bits.skip((flags & 2 ? 88 : 0) + (flags & 1 ? 8 : 0));
      bits.ue(); // sps_seq_parameter_set_id
      const chroma = bits.ue();
      if (chroma === 3) bits.skip(1); // separate_colour_plane_flag
      let width = bits.ue();
      let height = bits.ue();
      if (bits.u(1)) {
        // The window is in chroma samples: 4:2:0 halves both directions, 4:2:2 the width.
        const left = bits.ue();
        width -= (left + bits.ue()) * (chroma === 1 || chroma === 2 ? 2 : 1);
        const top = bits.ue();
        height -= (top + bits.ue()) * (chroma === 1 ? 2 : 1);
        if (left || top) return null;
      }
      return width > 0 && height > 0 ? { width, height } : null;
    } catch {
      return null;
    }
  }
  return null;
}
