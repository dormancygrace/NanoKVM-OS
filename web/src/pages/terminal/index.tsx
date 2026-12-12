import { useEffect, useEffectEvent, useRef, useState } from 'react';
import { FitAddon } from '@xterm/addon-fit';
import { WebglAddon } from '@xterm/addon-webgl';
import { Terminal as XtermTerminal } from '@xterm/xterm';
import { Button, Popover, Segmented } from 'antd';
import { ArrowLeftIcon, ListIcon, MinimizeIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';
import { useNavigate, useSearchParams } from 'react-router-dom';

import '@xterm/xterm/css/xterm.css';

import { getRecheck } from '@/api/auth.ts';
import { requestRecheck } from '@/lib/recheck.ts';
import { Head } from '@/components/head.tsx';
import { toggleFullscreen, useFullscreen } from '@/pages/desktop/menu/fullscreen/state.ts';
import { SerialForm } from '@/pages/desktop/menu/terminal/serial-port.tsx';
import { Sessions } from '@/pages/desktop/menu/terminal/sessions.tsx';
import { useTerminals } from '@/pages/desktop/menu/terminal/state.ts';

import { readSerialSession, storeSerialSession } from './launch.ts';
import { attachSerial } from './serial.ts';
import { attachShell, type ShellText } from './shell.ts';
import { buildSerialQuery } from './validater.ts';

const usbPort = '/dev/ttyGS0';

// A shell acts as root: the session confirms its password first (the server
// refuses the socket otherwise), then the terminal opens. alone: the page
// has the whole window, with nothing around it that leads back.
export const Terminal = ({ alone = true }: { alone?: boolean }) => {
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

  if (state === 'ready') return <TerminalPage alone={alone} />;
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

// The terminal under the choice of what it is attached to: the shell of the
// NanoKVM, the USB serial console (where the USB composition has one) or a
// serial port. The tab remembers the choice, so a reload returns to it. A
// shell outlives the change: coming back attaches to it again.
const TerminalPage = ({ alone }: { alone: boolean }) => {
  const { t } = useTranslation();
  const navigate = useNavigate();
  const [params] = useSearchParams();
  const fullscreen = useFullscreen();
  const { serialEnabled, sessions, maxSessions, refresh } = useTerminals();
  // the serial port in use, as a query; '' is the shell
  const [serial, setSerial] = useState(() => {
    const stored = readSerialSession();
    return stored.has('port') ? stored.toString() : '';
  });
  // the parameters of a serial port are being asked
  const [asking, setAsking] = useState(false);
  const port = new URLSearchParams(serial).get('port');
  const tab = asking ? 'serial' : !port ? 'shell' : port === usbPort ? 'usb' : 'serial';

  function attach(query: string) {
    storeSerialSession(query);
    setSerial(query);
    setAsking(false);
  }
  function choose(next: string) {
    if (next === 'shell') attach('');
    else if (next === 'usb') attach(new URLSearchParams({ port: usbPort }).toString());
    else setAsking(true);
  }

  const options = [
    { value: 'shell', label: 'NanoKVM' },
    ...(serialEnabled || tab === 'usb' ? [{ value: 'usb', label: t('terminal.usbSerial') }] : []),
    { value: 'serial', label: t('terminal.serialPort') }
  ];

  return (
    <div className="flex h-full w-full flex-col">
      <Head title={t('head.terminal')} />
      <div className="border-line bg-panel flex shrink-0 flex-wrap items-center gap-2 border-b px-3 py-2">
        {fullscreen ? (
          <Button
            type="text"
            aria-label={t('fullscreen.toggle')}
            title={t('fullscreen.toggle')}
            icon={<MinimizeIcon size={18} />}
            onClick={toggleFullscreen}
          />
        ) : (
          alone &&
          params.get('popout') !== '1' && (
            <Button
              type="text"
              aria-label={t('settings.back')}
              icon={<ArrowLeftIcon size={18} />}
              onClick={() => navigate('/overview')}
            />
          )
        )}
        <Segmented value={tab} options={options} onChange={choose} />
        {tab === 'serial' && !asking && (
          <>
            <code className="text-fg-muted text-sm">{port}</code>
            <Button size="small" onClick={() => setAsking(true)}>
              {t('terminal.changePort')}
            </Button>
          </>
        )}
        {sessions.length > 0 && (
          <Popover
            trigger="click"
            placement="bottomRight"
            onOpenChange={(open) => {
              if (open) void refresh();
            }}
            content={
              <div className="max-w-[min(360px,calc(100vw-3rem))] min-w-[240px]">
                <Sessions
                  divider={false}
                  sessions={sessions}
                  max={maxSessions}
                  onChange={() => void refresh()}
                />
              </div>
            }
          >
            <Button type="text" className="ml-auto" icon={<ListIcon size={16} />}>
              {t('terminal.sessionsShort', { count: sessions.length })}
            </Button>
          </Popover>
        )}
      </div>
      <div className="min-h-0 flex-1">
        {asking ? (
          <div className="mx-auto max-w-[480px] p-6">
            <SerialForm onSubmit={attach} />
          </div>
        ) : (
          <TerminalSession key={serial} query={serial} />
        )}
      </div>
    </div>
  );
};

// query: the serial port and its parameters; '' attaches to the shell.
const TerminalSession = ({ query }: { query: string }) => {
  const { t } = useTranslation();
  const element = useRef<HTMLDivElement>(null);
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
    const terminalEle = element.current;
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

    const searchParams = new URLSearchParams(query);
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
      searchParams.get('port') === usbPort,
      serialText()
    );
    refit = serial.resize;
    return () => {
      serial.dispose();
      terminal.dispose();
    };
  }, [query]);

  return (
    <div className="h-full w-full overflow-hidden bg-black">
      <div ref={element} className="h-full p-2"></div>
    </div>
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
