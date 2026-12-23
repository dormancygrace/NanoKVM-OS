import { useEffect, useEffectEvent, useRef, useState, type ReactNode } from 'react';
import { Alert, Button, Popover, Segmented, Spin } from 'antd';
import { useAtomValue } from 'jotai';
import { ArrowLeftIcon, ListIcon, MinimizeIcon, SquareTerminalIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';
import { useNavigate, useSearchParams } from 'react-router-dom';

import '@xterm/xterm/css/xterm.css';

import { getRecheck } from '@/api/auth.ts';
import { getSerialPorts, type SerialPort } from '@/api/hid-backend.ts';
import { requestRecheck, type RecheckTarget } from '@/lib/recheck.ts';
import {
  hidBackendOwner,
  kvmSwitchOwner,
  portLabel,
  portOwnerName,
  reservedPort,
  usbSerialPort
} from '@/lib/serial-ports.ts';
import { terminalStatusAtom, useXtermAtom } from '@/jotai/graphics';
import { useComputerAgent } from '@/hooks/useComputerAgent.ts';
import { Head } from '@/components/head.tsx';
import { toggleFullscreen, useFullscreen } from '@/pages/desktop/menu/fullscreen/state.ts';
import { Sessions } from '@/pages/desktop/menu/terminal/sessions.tsx';
import { useTerminals } from '@/pages/desktop/menu/terminal/state.ts';

import { attachComputer, type ComputerText } from './computer.ts';
import { loadEngine, type ConsoleEngine } from './engine';
import { readSerialSession, readShellSession, storeSerialSession } from './launch.ts';
import { SerialProfilePicker } from './serial-profile-picker.tsx';
import { attachSerial } from './serial.ts';
import { attachShell, type ShellText } from './shell.ts';
import { buildSerialQuery } from './validater.ts';

// alone: the page has the whole window, with nothing around it that leads
// back.
// kind: what the address names (/terminal/shell, usb, serial or computer); without one
// the page lists them.
export const Terminal = ({ alone = true, kind }: { alone?: boolean; kind?: string }) => (
  <TerminalPage alone={alone} kind={kind} />
);

// A shell acts as root, and the computer's as its user: the session confirms
// its password first (the server refuses the socket otherwise), then the
// terminal opens.
const Confirmed = ({ target, children }: { target: RecheckTarget; children: ReactNode }) => {
  const { t } = useTranslation();
  const [state, setState] = useState<'checking' | 'ready' | 'declined'>('checking');
  // asked again after a refusal
  const [attempt, setAttempt] = useState(0);

  useEffect(() => {
    let active = true;
    const left = new AbortController();
    void (async () => {
      const fresh = await getRecheck()
        .then((rsp) => rsp.code === 0 && rsp.data.fresh)
        .catch(() => false);
      const confirmed = fresh || (await requestRecheck(target, left.signal));
      if (active) setState(confirmed ? 'ready' : 'declined');
    })();
    return () => {
      active = false;
      left.abort();
    };
  }, [attempt, target]);

  if (state === 'ready') return children;
  return (
    state === 'declined' && (
      <div className="text-fg-muted flex h-full w-full flex-col items-center justify-center gap-3 p-4 text-sm">
        {t('terminal.passwordNeeded')}
        <Button
          onClick={() => {
            setState('checking');
            setAttempt(attempt + 1);
          }}
        >
          {t('terminal.passwordRetry')}
        </Button>
      </div>
    )
  );
};

// The page opens with the list of what a terminal can be attached to: the
// shell of the NanoKVM, the USB serial console (where the USB composition
// has one) or a serial port, and the shells that are running. Nothing is
// started before one is chosen. With a terminal open the same choice is the
// tabs above it. The tab remembers the choice, so a reload returns to it. A
// shell outlives the change: coming back attaches to it again.
const TerminalPage = ({ alone, kind }: { alone: boolean; kind?: string }) => {
  const { t } = useTranslation();
  const navigate = useNavigate();
  const [params] = useSearchParams();
  const fullscreen = useFullscreen();
  const { serialEnabled, sessions, maxSessions, refresh } = useTerminals();
  const computer = useComputerAgent();
  // What this tab had before a reload, or was opened for by the menu of the
  // remote screen: an address without a kind opens it.
  const [stored] = useState(() => {
    const port = readSerialSession().get('port');
    if (port) return port === usbSerialPort ? 'usb' : 'serial';
    return readShellSession() !== '' || params.get('popout') === '1' ? 'shell' : undefined;
  });
  // the serial port and its parameters, as a query; '' until they are given
  const [portQuery, setPortQuery] = useState(() => {
    const session = readSerialSession();
    const port = session.get('port');
    return port && port !== usbSerialPort ? session.toString() : '';
  });
  // the parameters of the serial port are being asked again
  const [asking, setAsking] = useState(false);
  const tab =
    kind === 'shell' || kind === 'usb' || kind === 'serial' || kind === 'computer' ? kind : stored;
  // Whether the port may be opened: a port that a function of this device has is not tried, whether the tab
  // remembers it from before or it was just chosen. undefined until the server has said; null when it is free.
  const [taken, setTaken] = useState<SerialPort | null>();
  const [attempt, setAttempt] = useState(0);
  const wanted = tab === 'serial' ? (new URLSearchParams(portQuery).get('port') ?? '') : '';
  useEffect(() => {
    if (!wanted) return;
    let active = true;
    void getSerialPorts()
      .then((rsp) => (rsp.code === 0 ? (reservedPort(rsp.data.ports, wanted) ?? null) : null))
      // not known: the server refuses a port that is not free anyway
      .catch(() => null)
      .then((port) => {
        if (active) setTaken(port);
      });
    return () => {
      active = false;
    };
  }, [wanted, attempt]);
  // The server would not open the port: whoever has it now is said, in place of the terminal.
  async function refused() {
    try {
      const rsp = await getSerialPorts();
      if (rsp.code !== 0) return;
      const port = rsp.data.ports.find((p) => p.device === wanted && (p.owner || p.external));
      if (port) setTaken(port);
    } catch {
      // the terminal keeps what the server said
    }
  }
  const checking = tab === 'serial' && !asking && portQuery !== '' && taken === undefined;
  const form = tab === 'serial' && (asking || !portQuery || Boolean(taken));
  const started = tab !== undefined && !form && !checking;
  const serial =
    tab === 'usb'
      ? new URLSearchParams({ port: usbSerialPort }).toString()
      : tab === 'serial'
        ? portQuery
        : '';
  // The list of the running shells is read when the page opens and when it
  // is opened; a shell this page starts is in it a moment later.
  useEffect(() => {
    if (!started) return;
    const timer = window.setTimeout(() => void refresh(), 2000);
    return () => window.clearTimeout(timer);
  }, [started, serial, refresh]);
  const port = new URLSearchParams(serial).get('port');

  // The tab remembers what its terminal is attached to.
  useEffect(() => {
    if (started && readSerialSession().toString() !== serial) storeSerialSession(serial);
  }, [started, serial]);

  function choose(next: string) {
    if (next === 'serial' && tab === 'serial') setAsking(true);
    else setAsking(false);
    const search = params.get('popout') === '1' ? '?popout=1' : '';
    navigate(`/terminal/${next}${search}`);
  }
  function attach(query: string) {
    setPortQuery(query);
    setAsking(false);
    setTaken(undefined);
    setAttempt(attempt + 1);
  }

  const renderer = useAtomValue(terminalStatusAtom);
  const options = [
    { value: 'shell', label: 'NanoKVM' },
    ...(serialEnabled || tab === 'usb' ? [{ value: 'usb', label: t('terminal.usbSerial') }] : []),
    { value: 'serial', label: t('terminal.serialPort') },
    ...(computer.terminal || tab === 'computer'
      ? [{ value: 'computer', label: t('computer.terminal') }]
      : [])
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
        {tab !== undefined ? (
          <Segmented value={tab} options={options} onChange={choose} />
        ) : (
          <span className="text-fg-muted px-1 text-sm">{t('terminal.choose')}</span>
        )}
        {tab === 'serial' && !form && (
          <>
            <code className="text-fg-muted text-sm" title={port ?? undefined}>
              {portLabel(port ?? '')}
            </code>
            <Button size="small" onClick={() => setAsking(true)}>
              {t('terminal.changePort')}
            </Button>
          </>
        )}
        {renderer && (
          <span className="text-fg-muted text-xs" title={renderer.reason}>
            {renderer.engine === 'ghostty' ? 'Ghostty' : 'xterm.js'} ·{' '}
            {
              { webgpu: 'WebGPU', webgl: 'WebGL2', dom: 'DOM', canvas: 'Canvas 2D' }[
                renderer.backend
              ]
            }
            {renderer.reason && ' ⚠'}
          </span>
        )}
        {tab !== undefined && (
          <Popover
            trigger="click"
            placement="bottomRight"
            onOpenChange={(open) => {
              if (open) void refresh();
            }}
            content={
              <div className="max-w-[min(360px,calc(100vw-3rem))] min-w-[240px]">
                {sessions.length === 0 && (
                  <div className="text-fg-muted px-2 py-1 text-sm">{t('terminal.noSessions')}</div>
                )}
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
              {sessions.length > 0
                ? t('terminal.sessionsShort', { count: sessions.length })
                : t('terminal.sessionsNone')}
            </Button>
          </Popover>
        )}
      </div>
      <div className="min-h-0 flex-1">
        {checking ? (
          <div className="flex justify-center p-10">
            <Spin />
          </div>
        ) : form ? (
          <div className="h-full overflow-auto px-4 py-6 sm:px-6 sm:py-10">
            {taken && !asking && (
              <Alert
                className="mx-auto mb-4 max-w-3xl"
                type="warning"
                showIcon
                title={
                  [hidBackendOwner, kvmSwitchOwner].includes(taken.owner)
                    ? t('settings.serialPorts.profileBusy', {
                        device: portLabel(taken.device),
                        owner: portOwnerName(t, taken),
                        where: `${t('settings.kvmSwitch.menu')} → ${t('settings.kvmSwitch.connectionMenu')}`
                      })
                    : t('settings.serialPorts.profileBusyOther', {
                        device: portLabel(taken.device),
                        owner: portOwnerName(t, taken)
                      })
                }
              />
            )}
            <SerialProfilePicker initialQuery={portQuery} onConnect={attach} />
          </div>
        ) : started ? (
          // (asked for each terminal: a refusal for one does not stand for the next)
          <Confirmed
            key={tab === 'computer' ? tab : serial}
            target={tab === 'computer' ? 'computer' : 'device'}
          >
            <TerminalSession
              query={serial}
              computer={tab === 'computer'}
              onRefused={() => void refused()}
            />
          </Confirmed>
        ) : (
          <div className="mx-auto flex max-w-[420px] flex-col gap-2 p-6">
            {[
              { value: 'shell', label: t('terminal.nanokvm') },
              ...(serialEnabled ? [{ value: 'usb', label: t('terminal.usbSerial') }] : []),
              { value: 'serial', label: t('terminal.serial') },
              ...(computer.terminal ? [{ value: 'computer', label: t('computer.terminal') }] : [])
            ].map((item) => (
              <button
                key={item.value}
                type="button"
                className="border-line bg-surface text-fg hover:bg-tint/10 flex min-h-13 cursor-pointer items-center gap-3 rounded-xl border px-3.5 text-left text-sm"
                onClick={() => choose(item.value)}
              >
                <SquareTerminalIcon size={18} />
                {item.label}
              </button>
            ))}
            <Sessions sessions={sessions} max={maxSessions} onChange={() => void refresh()} />
          </div>
        )}
      </div>
    </div>
  );
};

// query: the serial port and its parameters; '' attaches to the shell of the
// NanoKVM, or with computer to one on the computer.
const TerminalSession = ({
  query,
  computer = false,
  onRefused
}: {
  query: string;
  computer?: boolean;
  onRefused?: () => void;
}) => {
  const { t } = useTranslation();
  const element = useRef<HTMLDivElement>(null);
  // Switching parsers mid-session would discard scrollback and serial state.
  const useXterm = useAtomValue(useXtermAtom);
  const status = useAtomValue(terminalStatusAtom);
  const selectedEngine = useEffectEvent(() => loadEngine(useXterm));
  const invalidParameters = useEffectEvent(() =>
    t('terminal.invalidParameters', { defaultValue: 'Invalid serial parameters.' })
  );
  const refused = useEffectEvent(() => onRefused?.());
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
  const computerText = useEffectEvent((): ComputerText => ({
    ended: t('terminal.sessionEnded'),
    lost: t('terminal.disconnected'),
    busy: t('computer.terminalBusy'),
    unavailable: t('computer.terminalUnavailable'),
    failed: t('computer.terminalFailed'),
    declined: t('terminal.recheckDeclined')
  }));

  useEffect(() => {
    const terminalEle = element.current;
    if (!terminalEle) return;

    let disposed = false;
    let session: { resize(): void; dispose(): void } | undefined;
    let engine: ConsoleEngine | undefined;
    const refit = () => {
      if (session) session.resize();
      else engine?.fit();
    };
    void selectedEngine().then((open) => {
      if (disposed) return;
      engine = open(terminalEle, refit);
      engine.fit();
      const searchParams = new URLSearchParams(query);
      // The id to resume with belongs to what the tab was attached to: for
      // another port it is dropped before the socket opens, and a reload of
      // the same one keeps it.
      if (readSerialSession().toString() !== query) storeSerialSession(query);
      if (computer) {
        session = attachComputer(engine, terminalEle, computerText());
        return;
      }
      if (!searchParams.has('port')) {
        session = attachShell(engine, terminalEle, shellText());
        return;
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
        engine.terminal.writeln(invalidParameters());
        return;
      }
      session = attachSerial(
        engine,
        terminalEle,
        serialQuery,
        searchParams.get('port') === usbSerialPort,
        serialText(),
        refused
      );
    });
    return () => {
      disposed = true;
      session?.dispose();
      engine?.dispose();
    };
  }, [query, computer]);

  return (
    <div className="relative h-full w-full overflow-hidden bg-black p-2">
      {!status && (
        <div className="absolute inset-0 grid place-items-center">
          <Spin delay={200} />
        </div>
      )}
      <div ref={element} className="relative h-full"></div>
    </div>
  );
};
