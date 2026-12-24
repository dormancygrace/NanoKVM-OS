// Sends files to the computer through its agent, over one WebSocket
// (server-cpp/src/usb/agent.cpp, FilesPage). The computer grants how much of
// each file may be on its way, so nothing piles up in the browser or on the
// device.

export const maxComputerFiles = 256;
const chunkBytes = 64 * 1024;

export type FileState = 'waiting' | 'ok' | 'failed' | 'cancelled';
export type FileTransfer = {
  files: { name: string; size: number; sent: number; state: FileState; path: string }[];
  // Why the whole transfer ended early: a key of computer.transfer.errors.
  error: '' | 'unavailable' | 'invalid' | 'lost' | 'unreadable';
  ended: boolean;
};

export type TransferSource = {
  name: string;
  size: number;
  slice(start: number, end: number): { arrayBuffer(): Promise<ArrayBuffer> };
};

export type TransferSocket = {
  binaryType: string;
  onopen: ((event: Event) => void) | null;
  onmessage: ((event: MessageEvent) => void) | null;
  onclose: ((event: CloseEvent) => void) | null;
  send(data: string | ArrayBuffer): void;
  close(): void;
};

// Returns what cancels the transfer. update gets every new state; the last
// one has ended set.
export function sendFiles(
  sources: readonly TransferSource[],
  open: () => TransferSocket,
  update: (transfer: FileTransfer) => void
): () => void {
  let state: FileTransfer = {
    files: sources.map(({ name, size }) => ({ name, size, sent: 0, state: 'waiting', path: '' })),
    error: '',
    ended: false
  };
  const credit = sources.map(() => 0);
  const pumping = sources.map(() => false);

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
      ended: true
    });
    socket.close();
  };

  const pump = async (index: number) => {
    if (pumping[index]) return;
    pumping[index] = true;
    try {
      while (!state.ended) {
        const { sent, size, state: done } = state.files[index];
        const length = Math.min(chunkBytes, credit[index], size - sent);
        if (done !== 'waiting' || length <= 0) return;
        const data = await sources[index].slice(sent, sent + length).arrayBuffer();
        if (state.ended || state.files[index].state !== 'waiting') return;
        if (data.byteLength !== length) throw new Error('the file changed');
        const message = new Uint8Array(4 + length);
        new DataView(message.buffer).setUint32(0, index, true);
        message.set(new Uint8Array(data), 4);
        socket.send(message.buffer);
        credit[index] -= length;
        setFile(index, { sent: sent + length });
      }
    } catch {
      // The file is gone, changed or may not be read (a folder is one, too).
      end('failed', 'unreadable');
    } finally {
      pumping[index] = false;
    }
  };

  const socket = open();
  socket.binaryType = 'arraybuffer';
  socket.onopen = () => {
    if (state.ended) return socket.close();
    socket.send(JSON.stringify({ files: sources.map(({ name, size }) => ({ name, size })) }));
  };
  socket.onmessage = (event) => {
    if (state.ended || typeof event.data !== 'string') return;
    const message = JSON.parse(event.data) as
      | { type: 'credit'; file: number; bytes: number }
      | { type: 'done'; file: number; status: Exclude<FileState, 'waiting'>; path: string };
    if (!state.files[message.file]) return;
    if (message.type === 'credit') {
      credit[message.file] += message.bytes;
      void pump(message.file);
    } else if (message.type === 'done') {
      setFile(message.file, { state: message.status, path: message.path });
      if (state.files.every((file) => file.state !== 'waiting')) end('failed');
    }
  };
  socket.onclose = (event) =>
    end(
      'failed',
      event.reason === 'unavailable' || event.reason === 'invalid' ? event.reason : 'lost'
    );
  update(state);
  return () => end('cancelled');
}
