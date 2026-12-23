// How a video that plays from a buffer stays close to its newest picture.

// Behind by this much it plays a little faster, until the lag is down again.
// A browser needs a few decoded pictures ahead: with less it stops and starts,
// and drops pictures. So the limits grow with the time a picture is shown.
const fasterFrom = 0.12;
const fasterFromPictures = 4;
const fasterUntil = 0.06;
const fasterUntilPictures = 2.5;
const fasterRate = 1.05;
// Behind by this much it jumps, which only a key frame makes cheap: from
// another picture the browser would decode everything since the last one.
const jumpFrom = 0.4;
const keyframeRequestEvery = 2_000;

// Pictures this long before the shown one are removed, up to a key frame:
// removing part of a group of pictures takes the rest of the group with it.
const history = 2;

export type EdgeAction = {
  rate: number;
  seekTo?: number;
  requestKeyframe?: boolean;
};

export class LiveEdge {
  private keys: number[] = [];
  private rate = 1;
  private requested = -Infinity;

  // A key frame that starts at this second is in the buffer.
  key(start: number) {
    this.keys.push(start);
  }

  // position: the video's currentTime; end: the end of its buffer; picture: how
  // long the newest one is shown, all in seconds. now is in milliseconds.
  follow(position: number, end: number, picture: number, now: number): EdgeAction {
    const lag = end - position;
    if (lag >= jumpFrom) {
      const key = this.keys[this.keys.length - 1];
      // The key frame must save most of the lag.
      if (key !== undefined && key > position && end - key < jumpFrom / 2) {
        this.rate = 1;
        this.requested = -Infinity;
        return { rate: 1, seekTo: key };
      }
      this.rate = fasterRate;
      if (now - this.requested < keyframeRequestEvery) return { rate: this.rate };
      this.requested = now;
      return { rate: this.rate, requestKeyframe: true };
    }
    if (lag > Math.max(fasterFrom, fasterFromPictures * picture)) this.rate = fasterRate;
    else if (lag < Math.max(fasterUntil, fasterUntilPictures * picture)) this.rate = 1;
    return { rate: this.rate };
  }

  // Where the part of the buffer that may go ends; null when there is none.
  trim(position: number, start: number): number | null {
    let end: number | null = null;
    while (this.keys.length > 1 && this.keys[1] <= position - history) this.keys.shift();
    if (this.keys.length && this.keys[0] <= position - history && this.keys[0] > start)
      end = this.keys[0];
    return end;
  }
}
