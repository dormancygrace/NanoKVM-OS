// The key sequences of a KVM switch that is told a channel by keys. Written as presses parted by spaces, each the
// KeyboardEvent.code names of the keys held together, joined by "+": "ScrollLock ScrollLock Digit2".

export const maxPresses = 16;

const names: Record<string, string> = {
  ControlLeft: 'Ctrl',
  ControlRight: 'Right Ctrl',
  ShiftLeft: 'Shift',
  ShiftRight: 'Right Shift',
  AltLeft: 'Alt',
  AltRight: 'Right Alt',
  MetaLeft: 'Win',
  MetaRight: 'Right Win',
  ScrollLock: 'Scroll Lock',
  NumLock: 'Num Lock',
  CapsLock: 'Caps Lock',
  PrintScreen: 'Print Screen',
  Escape: 'Esc',
  ArrowUp: '↑',
  ArrowDown: '↓',
  ArrowLeft: '←',
  ArrowRight: '→',
  PageUp: 'Page Up',
  PageDown: 'Page Down',
  NumpadEnter: 'Num Enter',
  NumpadAdd: 'Num +',
  NumpadSubtract: 'Num −',
  NumpadMultiply: 'Num *',
  NumpadDivide: 'Num /',
  NumpadDecimal: 'Num .'
};

export function keyName(code: string) {
  if (names[code]) return names[code];
  const letter = /^(?:Key([A-Z])|Digit(\d))$/.exec(code);
  if (letter) return letter[1] ?? letter[2];
  const numpad = /^Numpad(\d)$/.exec(code);
  return numpad ? `Num ${numpad[1]}` : code;
}

// What each press of a sequence is called: ["Scroll Lock", "Scroll Lock", "2"].
export const pressNames = (sequence: string) =>
  sequence
    .split(/\s+/)
    .filter(Boolean)
    .map((press) => press.split('+').map(keyName).join(' + '));

// Sequences that many switches come with, for any channel.
const leads: Record<string, string> = {
  'scroll-scroll': 'ScrollLock ScrollLock',
  'ctrl-ctrl': 'ControlLeft ControlLeft',
  'num-num': 'NumLock NumLock',
  'caps-caps': 'CapsLock CapsLock'
};
export const keyPresets = Object.keys(leads).flatMap((lead) => [lead, `${lead}-enter`]);

export function presetSequence(preset: string, channel: number) {
  const enter = preset.endsWith('-enter');
  const lead = leads[enter ? preset.slice(0, -'-enter'.length) : preset];
  const digits = [...String(channel)].map((digit) => `Digit${digit}`);
  return [lead, ...digits, ...(enter ? ['Enter'] : [])].join(' ');
}

const isModifier = (code: string) => /^(?:Control|Shift|Alt|Meta)(?:Left|Right)$/.test(code);

// Records what is pressed: a press is one key with the modifiers that are down, or the modifiers alone when no key
// joined them. Keys that overlap in fast typing are presses one after another.
export class SequenceRecorder {
  private modifiers: string[] = [];
  private key = '';
  // something went down since the last press was taken
  private grew = false;
  private presses: string[] = [];

  private take() {
    if (this.grew && this.presses.length < maxPresses)
      this.presses.push([...this.modifiers, this.key].filter(Boolean).join('+'));
    this.grew = false;
  }

  down(code: string) {
    if (!code || code === this.key || this.modifiers.includes(code)) return;
    if (isModifier(code)) {
      this.modifiers.push(code);
    } else {
      if (this.key) this.take();
      this.key = code;
    }
    this.grew = true;
  }

  up(code: string) {
    if (code === this.key) {
      this.take();
      this.key = '';
    } else if (this.modifiers.includes(code)) {
      this.take();
      this.modifiers = this.modifiers.filter((modifier) => modifier !== code);
    }
  }

  get sequence() {
    return this.presses.join(' ');
  }
}
