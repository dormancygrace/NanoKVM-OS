// Sends files to the computer through its agent, over one WebSocket
// (server-cpp/src/usb/agent.cpp, FilesPage). The computer grants how much of
// each file may be on its way, so nothing piles up in the browser or on the
// device. With a key the computer keeps what has arrived when the connection
// breaks, and the transfer goes on from there.

export const maxComputerFiles = 256;
const chunkBytes = 64 * 1024;
const retryMs = 3000;
// The computer keeps what has arrived for as long.
const giveUpMs = 10 * 60 * 1000;

export type FileState = 'waiting' | 'ok' | 'failed' | 'cancelled';
// Where the files go: the Downloads folder, or the clipboard, there as files
// or as a text.
export type TransferTarget = 'downloads' | 'files' | 'text';
// What became of the way to the clipboard. kept: somebody at the computer
// copied something later, and that stays there.
export type Placed = 'ok' | 'failed' | 'space' | 'kept';
export type TransferOptions = {
  key: string;
  target: TransferTarget;
  // How long ago the content was copied in this browser, in milliseconds.
  since?: () => number;
};
export type FileTransfer = {
  files: { name: string; size: number; sent: number; state: FileState; path: string }[];
  // Why the whole transfer ended early: a key of computer.transfer.errors.
  error: '' | 'unavailable' | 'invalid' | 'lost' | 'unreadable' | 'space' | 'clipboard';
  ended: boolean;
  target: TransferTarget;
  placed?: Placed;
  // The connection broke, and the transfer goes on once it is back.
  waiting: boolean;
};

export type TransferSource = {
  name: string;
  size: number;
  slice(start: number, end: number): { arrayBuffer(): Promise<ArrayBuffer> };
};

const compareBytes = 4 * 1024 * 1024;

// Word by word: byte by byte a large file holds up the page.
function sameBytes(a: ArrayBuffer, b: ArrayBuffer): boolean {
  if (a.byteLength !== b.byteLength) return false;
  const words = Math.floor(a.byteLength / 4);
  const [aWords, bWords] = [a, b].map((from) => new Uint32Array(from, 0, words));
  for (let at = 0; at < words; at++) if (aWords[at] !== bWords[at]) return false;
  const [aRest, bRest] = [a, b].map((from) => new Uint8Array(from, words * 4));
  return aRest.every((byte, at) => byte === bRest[at]);
}

// Whether both lists are the same files with the same content. Names, sizes
// and times are not enough: files from two folders can share them all.
export async function sameFiles(a: readonly File[], b: readonly File[]): Promise<boolean> {
  const described = (files: readonly File[]) =>
    JSON.stringify(files.map((file) => [file.name, file.size, file.lastModified]));
  if (described(a) !== described(b)) return false;
  try {
    for (const [index, file] of a.entries()) {
      for (let start = 0; start < file.size; start += compareBytes) {
        const [one, other] = await Promise.all(
          [file, b[index]].map((from) => from.slice(start, start + compareBytes).arrayBuffer())
        );
        if (!sameBytes(one, other)) return false;
      }
    }
    return true;
  } catch {
    // One of them is gone or was changed.
    return false;
  }
}

export type TransferSocket = {
  binaryType: string;
  onopen: ((event: Event) => void) | null;
  onmessage: ((event: MessageEvent) => void) | null;
  onclose: ((event: CloseEvent) => void) | null;
  send(data: string | ArrayBuffer): void;
  close(): void;
};

type Message =
  | { type: 'resume'; file: number; sent: number }
  | { type: 'credit'; file: number; bytes: number }
  | { type: 'done'; file: number; status: Exclude<FileState, 'waiting'>; path: string }
  | { type: 'placed'; status: Placed };

// Returns what cancels the transfer. update gets every new state; the last
// one has ended set.
export function sendFiles(
  sources: readonly TransferSource[],
  open: () => TransferSocket,
  update: (transfer: FileTransfer) => void,
  options?: TransferOptions
): () => void {
  let state: FileTransfer = {
    files: sources.map(({ name, size }) => ({ name, size, sent: 0, state: 'waiting', path: '' })),
    error: '',
    ended: false,
    target: options?.target ?? 'downloads',
    waiting: false
  };
  const toClipboard = state.target !== 'downloads';
  let socket: TransferSocket;
  let credit = sources.map(() => 0);
  let pumping = sources.map(() => false);
  // The computer answered at least once, and when it did last.
  let heard = 0;
  let retry: ReturnType<typeof setTimeout> | undefined;

  const set = (next: Partial<FileTransfer>) => {
    state = { ...state, ...next };
    update(state);
  };
  const setFile = (index: number, next: Partial<FileTransfer['files'][number]>) =>
    set({ files: state.files.map((file, i) => (i === index ? { ...file, ...next } : file)) });
  // What has not arrived by now does not.
  const end = (rest: FileState, error: FileTransfer['error'] = '') => {
    if (state.ended) return;
    set({
      files: state.files.map((file) =>
        file.state === 'waiting' ? { ...file, state: rest } : file
      ),
      error,
      ended: true,
      waiting: false
    });
    clearTimeout(retry);
    socket.close();
  };

  const pump = async (index: number) => {
    if (pumping[index]) return;
    pumping[index] = true;
    // A read that ends after the connection did is for nobody.
    const here = socket;
    try {
      while (!state.ended && here === socket) {
        const { sent, size, state: done } = state.files[index];
        const length = Math.min(chunkBytes, credit[index], size - sent);
        if (done !== 'waiting' || length <= 0) return;
        const data = await sources[index].slice(sent, sent + length).arrayBuffer();
        if (state.ended || here !== socket || state.files[index].state !== 'waiting') return;
        if (data.byteLength !== length) throw new Error('the file changed');
        const message = new Uint8Array(4 + length);
        new DataView(message.buffer).setUint32(0, index, true);
        message.set(new Uint8Array(data), 4);
        socket.send(message.buffer);
        credit[index] -= length;
        setFile(index, { sent: sent + length });
      }
    } catch {
      if (here !== socket) return;
      // The file is gone, changed or may not be read (a folder is one, too).
      end('failed', 'unreadable');
    } finally {
      if (here === socket) pumping[index] = false;
    }
  };

  const connect = () => {
    const here = open();
    socket = here;
    credit = sources.map(() => 0);
    pumping = sources.map(() => false);
    here.binaryType = 'arraybuffer';
    here.onopen = () => {
      if (state.ended) return here.close();
      const files = sources.map(({ name, size }) => ({ name, size }));
      here.send(
        JSON.stringify(
          options
            ? { files, key: options.key, target: options.target, since: options.since?.() }
            : { files }
        )
      );
    };
    here.onmessage = (event) => {
      if (state.ended || typeof event.data !== 'string') return;
      receive(JSON.parse(event.data) as Message);
    };
    here.onclose = (event) => {
      if (state.ended || here !== socket) return;
      const refused = event.reason === 'unavailable' || event.reason === 'invalid';
      const wait =
        options && heard > 0 && event.reason !== 'invalid' && Date.now() - heard < giveUpMs;
      if (!wait) return end('failed', refused ? (event.reason as 'unavailable') : 'lost');
      // What the computer has it says at the start of the next connection.
      set({
        files: state.files.map((file) => ({ ...file, sent: 0, state: 'waiting', path: '' })),
        waiting: true
      });
      retry = setTimeout(connect, retryMs);
    };
  };

  const receive = (message: Message) => {
    heard = Date.now();
    if (state.waiting) set({ waiting: false });
    if (message.type === 'placed') {
      set({ placed: message.status });
      const errors = { ok: '', kept: '', space: 'space', failed: 'clipboard' } as const;
      const rest = { ok: 'ok', kept: 'cancelled', space: 'failed', failed: 'failed' } as const;
      return end(rest[message.status], errors[message.status]);
    }
    if (!state.files[message.file]) return;
    if (message.type === 'resume') {
      setFile(message.file, { sent: message.sent });
    } else if (message.type === 'credit') {
      credit[message.file] += message.bytes;
      void pump(message.file);
    } else if (message.type === 'done') {
      setFile(message.file, { state: message.status, path: message.path });
      if (state.files.some((file) => file.state === 'waiting')) return;
      // The clipboard has them only once the computer says so.
      if (!toClipboard || state.files.some((file) => file.state !== 'ok')) end('failed');
    }
  };

  connect();
  update(state);
  return () => {
    // Without this the computer would keep what has arrived.
    if (heard > 0 && !state.ended && !state.waiting) socket.send(JSON.stringify({ cancel: true }));
    end('cancelled');
  };
}
