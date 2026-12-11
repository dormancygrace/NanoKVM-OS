import { useEffect, useEffectEvent, useState } from 'react';
import { FitAddon } from '@xterm/addon-fit';
import { WebglAddon } from '@xterm/addon-webgl';
import { Terminal as XtermTerminal } from '@xterm/xterm';
import { useTranslation } from 'react-i18next';

import '@xterm/xterm/css/xterm.css';

import { getRecheck } from '@/api/auth.ts';
import { requestRecheck } from '@/lib/recheck.ts';
import { Head } from '@/components/head.tsx';

import { readSerialSession } from './launch.ts';
import { attachSerial } from './serial.ts';
import { attachShell, type ShellText } from './shell.ts';
import { buildSerialQuery } from './validater.ts';

// A shell acts as root: the session confirms its password first (the server
// refuses the socket otherwise), then the terminal opens.
export const Terminal = () => {
  const { t } = useTranslation();
  const [state, setState] = useState<'checking' | 'ready' | 'declined'>('checking');

  useEffect(() => {
    let active = true;
    void (async () => {
      const fresh = await getRecheck()
        .then((rsp) => rsp.code === 0 && rsp.data.fresh)
        .catch(() => false);
      const confirmed = fresh || (await requestRecheck());
      if (active) setState(confirmed ? 'ready' : 'declined');
    })();
    return () => {
      active = false;
    };
  }, []);

  if (state === 'ready') return <TerminalSession />;
  return (
    <>
      <Head title={t('head.terminal')} />
      {state === 'declined' && (
        <div className="text-fg-muted flex h-full w-full items-center justify-center p-4 text-sm">
          {t('recheck.declined')}
        </div>
      )}
    </>
  );
};

const TerminalSession = () => {
  const { t } = useTranslation();
  const invalidParameters = useEffectEvent(() =>
    t('terminal.invalidParameters', { defaultValue: 'Invalid serial parameters.' })
  );
  const serialText = useEffectEvent(() => ({
    disconnected: t('terminal.disconnected'),
    reconnecting: t('inputConnection.reconnecting'),
    takenOver: t('terminal.takenOver')
  }));
  const shellText = useEffectEvent((): ShellText => ({
    reconnecting: t('terminal.reconnecting'),
    takenOver: t('terminal.takenOver'),
    closed: t('terminal.sessionClosed'),
    ended: t('terminal.sessionEnded'),
    gone: t('terminal.sessionGone'),
    limit: t('terminal.sessionLimit'),
    declined: t('terminal.recheckDeclined')
  }));

  useEffect(() => {
    const terminalEle = document.getElementById('terminal');
    if (!terminalEle) return;

    const terminal = new XtermTerminal({
      cursorBlink: true
    });

    const fitAddon = new FitAddon();
    terminal.loadAddon(fitAddon);
    terminal.open(terminalEle);
    // What a change of the cell size calls: the fit, and with a session its
    // new size to the other end.
    let refit = () => fitAddon.fit();
    drawWithWebgl(terminal, () => refit());
    fitAddon.fit();

    const searchParams = readSerialSession();
    if (!searchParams.has('port')) {
      const shell = attachShell(terminal, fitAddon, terminalEle, shellText());
      refit = shell.resize;
      return () => {
        shell.dispose();
        terminal.dispose();
      };
    }
    const serialQuery = buildSerialQuery({
      port: searchParams.get('port'),
      baud: searchParams.get('baud'),
      parity: searchParams.get('parity'),
      flowControl: searchParams.get('flowControl'),
      dataBits: searchParams.get('dataBits'),
      stopBits: searchParams.get('stopBits')
    });
    if (serialQuery === null) {
      terminal.writeln(invalidParameters());
      return () => terminal.dispose();
    }
    const serial = attachSerial(
      terminal,
      fitAddon,
      terminalEle,
      serialQuery,
      searchParams.get('port') === '/dev/ttyGS0',
      serialText()
    );
    refit = serial.resize;
    return () => {
      serial.dispose();
      terminal.dispose();
    };
  }, []);

  return (
    <>
      <Head title={t('head.terminal')} />

      <div className="h-full w-full overflow-hidden bg-black">
        <div id="terminal" className="h-full p-2"></div>
      </div>
    </>
  );
};

// Draws the terminal with WebGL instead of one DOM element per row and run of
// text. A browser without WebGL2, or one that takes the context away, keeps
// the DOM renderer. Its cells may be of another width, and the container did
// not change, so the loss of the context asks for a new fit.
function drawWithWebgl(terminal: XtermTerminal, refit: () => void) {
  try {
    const webgl = new WebglAddon();
    webgl.onContextLoss(() => {
      webgl.dispose();
      refit();
    });
    terminal.loadAddon(webgl);
  } catch {
    // the DOM renderer stays
  }
}
