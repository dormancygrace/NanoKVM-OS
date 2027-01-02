import { Fragment, useEffect, useLayoutEffect, useMemo, useRef, useState } from 'react';
import { Alert, Button, Input, Select } from 'antd';
import clsx from 'clsx';
import { useAtomValue } from 'jotai';
import { DownloadIcon, SettingsIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';
import { Link, useSearchParams } from 'react-router-dom';

import {
  computerLogFile,
  getComputerLog,
  getComputerLogSettings,
  type ComputerLogEntry,
  type ComputerLogStatus
} from '@/api/computer-log.ts';
import { formatDeviceTime } from '@/lib/date-time.ts';
import { pollWhileVisible } from '@/lib/visible-poll.ts';
import { timePreferencesAtom } from '@/hooks/useDeviceTime.ts';
import { Head } from '@/components/head.tsx';
import { PageLoading } from '@/components/ui/page-loading.tsx';
import { settingsPath } from '@/pages/overview/paths.ts';

const interval = 2000;
// As many entries as the page holds; older ones are loaded again when asked for.
const maxEntries = 5000;

type Log = {
  id: string;
  begin: number;
  end: number;
  more: boolean;
  entries: ComputerLogEntry[];
  crashedAt: number;
  saved: boolean;
  // counts what was asked for anew, such as with another filter
  load: number;
};

// Whether the entries go back to the crash.
const reaches = (log: Pick<Log, 'entries' | 'more' | 'crashedAt'>) =>
  !log.more || log.entries.some((entry) => entry.received <= log.crashedAt);

const tone = (level: number) =>
  level < 0 || level === 5 || level === 6
    ? 'text-fg-muted'
    : level <= 3
      ? 'text-danger'
      : level === 4
        ? 'text-warning'
        : 'text-fg-muted opacity-70';

// The agent sends what was there before too, each with the date the computer
// wrote it at, so that is the time to show.
const agentTime = (entry: ComputerLogEntry) =>
  entry.via === 'agent' ? Date.parse(entry.time) || 0 : 0;

// What the managed computer sent of its own log (docs/COMPUTER-LOG.md): the
// newest at the end, older ones on request, new ones as they come. Everything
// in it is the computer's text and is shown as text only. With ?crash=ID it is
// the log of a crash, which stays as it is, opened at the moment of the crash.
export const ComputerLogPage = () => {
  const { t, i18n } = useTranslation('translation', { keyPrefix: 'computerLog' });
  const time = useAtomValue(timePreferencesAtom);
  const [params] = useSearchParams();
  const crash = params.get('crash') ?? undefined;
  const [status, setStatus] = useState<ComputerLogStatus>();
  const [log, setLog] = useState<Log>();
  const [failed, setFailed] = useState(false);
  const [loadingOlder, setLoadingOlder] = useState(false);
  const [reload, setReload] = useState(0);
  const [level, setLevel] = useState(7);
  const [source, setSource] = useState<string>();
  const [search, setSearch] = useState('');
  const [text, setText] = useState('');
  const viewer = useRef<HTMLDivElement>(null);
  const moment = useRef<HTMLDivElement>(null);
  // At the end the list follows what comes; away from it the place stays.
  const atEnd = useRef(true);
  const lastTop = useRef(0);
  const place = useRef<{ row: Element; top: number }>(undefined);
  const frame = useRef(0);
  const latest = useRef<Log>(undefined);
  const generation = useRef(0);

  const show = (next: Log) => {
    latest.current = next;
    setLog(next);
  };

  useEffect(() => {
    const timer = setTimeout(() => setText(search.trim()), 300);
    return () => clearTimeout(timer);
  }, [search]);

  useEffect(() => {
    let active = true;
    const read = () =>
      getComputerLogSettings()
        .then((rsp) => {
          if (active && rsp.code === 0) setStatus(rsp.data);
        })
        .catch(() => {});
    void read();
    const stop = pollWhileVisible(() => void read(), 10000);
    return () => {
      active = false;
      stop();
    };
  }, []);

  useEffect(() => {
    const controller = new AbortController();
    const mine = ++generation.current;
    const filter = { level, source, text: text || undefined, crash };
    let pending = false;
    latest.current = undefined;
    atEnd.current = !crash;
    const read = async () => {
      // Keep the page still while reading older entries. The next poll at the
      // end catches up from the same position or loads the latest page.
      if (pending || (latest.current && !atEnd.current)) return;
      pending = true;
      try {
        const before = latest.current;
        let rsp = await getComputerLog({ ...filter, after: before?.end }, controller.signal);
        // More has come than one answer holds, or the NanoKVM has started anew: from the end again.
        const anew = before && rsp.code === 0 && (rsp.data.log !== before.id || rsp.data.more);
        if (anew) rsp = await getComputerLog(filter, controller.signal);
        if (generation.current !== mine || (latest.current && !atEnd.current)) return;
        if (rsp.code !== 0) throw new Error(rsp.msg);
        setFailed(false);
        const { log: id, end, entries, crashedAt, saved } = rsp.data;
        let { begin, more } = rsp.data;
        // Older ones may have been added while this was asked.
        const now = latest.current;
        if (!now || anew) {
          // Much may have come after a crash: back to its moment.
          while (crash && entries.length < maxEntries && !reaches({ entries, more, crashedAt })) {
            const older = await getComputerLog({ ...filter, before: begin }, controller.signal);
            if (generation.current !== mine) return;
            if (older.code !== 0) throw new Error(older.msg);
            if (older.data.log !== id) {
              setReload((count) => count + 1);
              return;
            }
            entries.unshift(...older.data.entries);
            ({ begin, more } = older.data);
          }
          show({ id, begin, end, more, entries, crashedAt, saved, load: mine });
        } else if (end !== now.end) {
          const all = [...now.entries, ...entries];
          const kept = all.slice(-maxEntries);
          const cut = kept.length < all.length;
          show({
            ...now,
            begin: cut ? kept[0].position : now.begin,
            end,
            more: cut || now.more,
            entries: kept
          });
        }
      } catch {
        if (generation.current === mine && !controller.signal.aborted) setFailed(true);
      } finally {
        pending = false;
      }
    };
    void read();
    const stop = crash ? undefined : pollWhileVisible(() => void read(), interval);
    return () => {
      controller.abort();
      stop?.();
    };
  }, [level, source, text, crash, reload]);

  const older = async () => {
    const mine = generation.current;
    const from = latest.current;
    if (!from || loadingOlder) return;
    setLoadingOlder(true);
    try {
      const rsp = await getComputerLog({
        before: from.begin,
        level,
        source,
        text: text || undefined,
        crash
      });
      const now = latest.current;
      if (generation.current !== mine) return;
      if (rsp.code !== 0) throw new Error(rsp.msg);
      // A refresh may have replaced the page while this request was in flight.
      if (!now || now.id !== from.id || now.begin !== from.begin) return;
      // The log of the crash has been saved meanwhile, or the NanoKVM has started anew: other positions.
      if (now.id !== rsp.data.log) {
        setReload((count) => count + 1);
        return;
      }
      setFailed(false);
      const edge = viewer.current?.getBoundingClientRect().top ?? 0;
      const rows = [...(viewer.current?.querySelectorAll('[data-entry]') ?? [])];
      const row = rows.find((one) => one.getBoundingClientRect().bottom > edge);
      place.current = row && { row, top: row.getBoundingClientRect().top };
      show({
        ...now,
        begin: rsp.data.begin,
        more: rsp.data.more,
        entries: [...rsp.data.entries, ...now.entries]
      });
    } catch {
      if (generation.current === mine) setFailed(true);
    } finally {
      setLoadingOlder(false);
    }
  };

  useLayoutEffect(() => {
    const element = viewer.current;
    if (!element) return;
    if (place.current) {
      // What was at the top stays there. New lines take their real height in
      // the next frames, and some browsers keep the place too, so look again.
      const { row, top } = place.current;
      place.current = undefined;
      let frames = 5;
      const keep = () => {
        element.scrollTop += row.getBoundingClientRect().top - top;
        if (frames-- > 0) frame.current = requestAnimationFrame(keep);
      };
      keep();
    } else if (atEnd.current) {
      element.scrollTop = element.scrollHeight;
    }
  }, [log]);

  // Lines take their real height only once they are drawn, which makes the
  // list longer after it was scrolled to its end.
  const shown = !!log;
  const reached = !!log && reaches(log);
  useEffect(() => {
    if (!reached || !moment.current) return;
    cancelAnimationFrame(frame.current);
    moment.current.scrollIntoView({ block: 'center' });
  }, [log?.load, reached]);
  useEffect(() => {
    const element = viewer.current;
    const content = element?.firstElementChild;
    if (!shown || !content) return;
    const observer = new ResizeObserver(() => {
      if (atEnd.current) element.scrollTop = element.scrollHeight;
    });
    observer.observe(content);
    observer.observe(element);
    return () => observer.disconnect();
  }, [shown]);

  const sources = useMemo(() => {
    const found = new Set(log?.entries.map((entry) => entry.source).filter(Boolean));
    if (source) found.add(source);
    return [...found].sort((a, b) => a.localeCompare(b));
  }, [log, source]);

  const filtered = level < 7 || !!source || !!text;
  // Neither a copy nor anything in memory.
  const gone = !!crash && !!log && !log.saved && !log.entries.length && !filtered;
  const settings = settingsPath('computer-log');
  const refused = status?.counts.refused ? status.counts.refusedFrom : '';

  // Where the crash was among the entries: before the first that came after it.
  const after = log?.entries.findIndex((entry) => entry.received > log.crashedAt) ?? -1;
  const crashIndex =
    !crash || !reached || !log.entries.length ? -1 : after < 0 ? log.entries.length : after;
  const crashLine = (
    <div ref={moment} className="text-danger my-1 flex items-center gap-3 px-1 font-sans text-xs">
      <span className="bg-danger h-px flex-1" />
      {t('crashHere')}
      <span className="bg-danger h-px flex-1" />
    </div>
  );

  return (
    <div className="box-border flex h-full min-h-0 flex-col gap-3 p-4">
      <Head title={t('title')} />
      <div className="flex flex-wrap items-center gap-2">
        <Select
          className="min-w-36 flex-1 md:max-w-56"
          aria-label={t('level')}
          value={level}
          onChange={setLevel}
          options={[7, 6, 5, 4, 3, 2].map((value) => ({
            value,
            label: value === 7 ? t('allLevels') : t('atLeast', { level: t(`levels.${value}`) })
          }))}
        />
        <Select
          className="min-w-36 flex-1 md:max-w-56"
          aria-label={t('source')}
          allowClear
          showSearch
          placeholder={t('allSources')}
          value={source}
          onChange={setSource}
          options={sources.map((value) => ({ value, label: value }))}
        />
        <Input
          className="min-w-48 flex-[2]"
          allowClear
          aria-label={t('search')}
          placeholder={t('search')}
          value={search}
          onChange={(event) => setSearch(event.target.value)}
        />
        <Button
          icon={<DownloadIcon size={16} />}
          href={computerLogFile(crash)}
          download
          disabled={gone}
        >
          {t('download')}
        </Button>
        <Link to={settings}>
          <Button aria-label={t('openSettings')} icon={<SettingsIcon size={16} />} />
        </Link>
      </div>
      {failed && <Alert type="error" showIcon title={t('failed')} />}
      {status?.error && <Alert type="error" showIcon title={status.error} />}
      {crash && log && (
        <Alert
          type={log.saved || log.entries.length > 0 ? 'info' : 'warning'}
          showIcon
          title={t(log.saved ? 'crashSaved' : log.entries.length > 0 ? 'crashLive' : 'crashGone', {
            time: formatDeviceTime(log.crashedAt, time, i18n.language, true)
          })}
          action={<Link to="/computer-log">{t('whole')}</Link>}
        />
      )}
      {!crash && status?.mode === 'off' && (
        <Alert
          type="info"
          showIcon
          title={t('off')}
          action={<Link to={settings}>{t('openSettings')}</Link>}
        />
      )}
      {!crash && status?.mode !== 'off' && refused && (
        <Alert
          type="warning"
          showIcon
          title={t('refused', { address: refused })}
          action={<Link to={settings}>{t('openSettings')}</Link>}
        />
      )}
      {!log && !failed && <PageLoading />}
      {log && (
        <div
          ref={viewer}
          role="log"
          tabIndex={0}
          aria-label={t('title')}
          className="border-line bg-shade/30 min-h-0 flex-1 overflow-auto rounded-lg border p-2 font-mono text-xs leading-5 focus-visible:outline-2 focus-visible:outline-blue-400"
          onScroll={(event) => {
            const { scrollHeight, scrollTop, clientHeight } = event.currentTarget;
            // Only who goes up leaves the end: the list may have grown.
            if (scrollHeight - scrollTop - clientHeight < 24) atEnd.current = true;
            else if (scrollTop < lastTop.current) atEnd.current = false;
            lastTop.current = scrollTop;
          }}
        >
          <div>
            {log.more && (
              <div className="pb-2 text-center">
                <Button size="small" loading={loadingOlder} onClick={() => void older()}>
                  {t('older')}
                </Button>
                {crash && !reached && (
                  <p className="text-danger m-0 pt-2 font-sans text-xs">{t('crashEarlier')}</p>
                )}
              </div>
            )}
            {log.entries.length === 0 && (
              <p className="text-fg-muted m-0 p-4 text-center font-sans text-sm">
                {filtered ? t('noMatch') : t('empty')}
              </p>
            )}
            {log.entries.map((entry, i) => (
              <Fragment key={entry.position}>
                {i === crashIndex && crashLine}
                <div
                  data-entry
                  className="hover:bg-tint/5 flex flex-wrap gap-x-3 px-1 [contain-intrinsic-size:auto_20px] [content-visibility:auto]"
                >
                  <span
                    className="text-fg-muted shrink-0 whitespace-nowrap"
                    title={
                      agentTime(entry)
                        ? t('arrived', {
                            time: formatDeviceTime(entry.received, time, i18n.language, true)
                          })
                        : entry.time && t('computerTime', { time: entry.time })
                    }
                  >
                    {formatDeviceTime(
                      agentTime(entry) || entry.received,
                      time,
                      i18n.language,
                      true
                    )}
                  </span>
                  {entry.skipped > 0 ? (
                    <span className="text-warning">
                      {entry.via === 'agent'
                        ? t('skippedAgent', { count: entry.skipped })
                        : t('skipped', { count: entry.skipped, from: entry.from || '?' })}
                    </span>
                  ) : (
                    <>
                      <span className={clsx('w-20 shrink-0', tone(entry.level))}>
                        {entry.level < 0 ? '–' : t(`levels.${entry.level}`)}
                      </span>
                      <span
                        className="text-info max-w-48 shrink-0 truncate md:w-32"
                        title={[entry.via, entry.from, entry.host].filter(Boolean).join(' · ')}
                      >
                        {entry.source || entry.host || entry.from}
                        {entry.code && ` ${entry.code}`}
                      </span>
                      <span className="min-w-60 flex-1 break-words whitespace-pre-wrap">
                        {entry.text}
                        {entry.cut && <span className="text-fg-muted"> … {t('cut')}</span>}
                      </span>
                    </>
                  )}
                </div>
              </Fragment>
            ))}
            {crashIndex === log.entries.length && crashLine}
          </div>
        </div>
      )}
      {!crash && <p className="text-fg-muted m-0 text-xs">{t('kept')}</p>}
    </div>
  );
};
