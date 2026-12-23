// The computer agent: JetKVM's IP-KVM OS Services on the computer, reached
// over USB. What it can do now (server-cpp/src/usb/agent.cpp).
export type ComputerAgent = {
  connected: boolean;
  system: '' | 'windows' | 'macos' | 'linux';
  // The computer's clipboard can be read.
  read: boolean;
  // The computer's clipboard can be written, and the shortcut that pastes it;
  // '' when it cannot.
  paste: '' | 'meta+v' | 'shift+insert' | 'ctrl+v';
  files: boolean;
  terminal: boolean;
};

export const noComputerAgent: ComputerAgent = {
  connected: false,
  system: '',
  read: false,
  paste: '',
  files: false,
  terminal: false
};

// The most text one clipboard message carries, in bytes of UTF-8.
export const maxClipboardBytes = 65528;
export const clipboardBytes = (text: string) => new TextEncoder().encode(text).length;

// The keys of a paste shortcut, as KeyboardEvent.code names them.
export const pasteKeys: Record<Exclude<ComputerAgent['paste'], ''>, readonly [string, string]> = {
  'meta+v': ['MetaLeft', 'KeyV'],
  'shift+insert': ['ShiftLeft', 'Insert'],
  'ctrl+v': ['ControlLeft', 'KeyV']
};

export const sameComputerAgent = (a: ComputerAgent, b: ComputerAgent) =>
  (Object.keys(noComputerAgent) as (keyof ComputerAgent)[]).every((key) => a[key] === b[key]);
