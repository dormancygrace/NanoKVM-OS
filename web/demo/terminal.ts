import type { ConsoleEngine } from '@/pages/terminal/engine';

// A small read-only transcript. No input ever reaches a shell.
export function attachShell(engine: ConsoleEngine) {
  const replies = new Map([
    ['help', 'Available commands: hostname, uname -m, uptime, whoami, clear'],
    ['hostname', 'nanokvm-demo'],
    ['uname -m', 'riscv64'],
    ['uptime', 'up 2 days, 05:40'],
    ['whoami', 'demo']
  ]);
  const write = (s: string) => engine.write(new TextEncoder().encode(s));
  const prompt = 'demo@nanokvm-demo:~$ ';
  let line = '';
  engine.fit();
  write('NanoKVM OS · simulated terminal. Type help.\r\n' + prompt);
  const reader = engine.onData((input, user) => {
    if (!user) return;
    for (const c of input) {
      if (c === '\r') {
        write(
          line === 'clear'
            ? '\x1b[2J\x1b[H'
            : '\r\n' + (line ? (replies.get(line.trim()) ?? 'Unavailable in demo') + '\r\n' : '')
        );
        line = '';
        write(prompt);
      } else if (c === '\x7f' && line) {
        line = line.slice(0, -1);
        write('\b \b');
      } else if (c >= ' ' && c <= '~' && line.length < 100) {
        line += c;
        write(c);
      }
    }
  });
  return { resize: () => engine.fit(), dispose: () => reader.dispose() };
}
export { attachShell as attachSerial };
