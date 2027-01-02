import { useEffect, useMemo, useState } from 'react';
import { Alert, Button, Input, Select } from 'antd';
import { useAtomValue } from 'jotai';
import { useTranslation } from 'react-i18next';
import { Link } from 'react-router-dom';

import { formatDeviceTime } from '@/lib/date-time.ts';
import { http } from '@/lib/http';
import { pollWhileVisible } from '@/lib/visible-poll.ts';
import { timePreferencesAtom } from '@/hooks/useDeviceTime.ts';
import { PageLoading } from '@/components/ui/page-loading.tsx';
import { StatusBadge } from '@/components/ui/settings.tsx';

type Entry = {
  seq: number;
  time: string;
  kind: string;
  severity: 'info' | 'warning' | 'critical';
  title: string;
  body: string;
  // The recording saved with a crash (Video > Recorder), or empty.
  recording?: string;
  // The crash in the computer's log (Computer log), or empty.
  crash?: string;
};

const tones = { info: 'neutral', warning: 'warning', critical: 'danger' } as const;

// The groups of events, in the filter's order (the journal's kinds).
const KINDS = ['power', 'hdmi', 'screen', 'security', 'action', 'settings', 'system', 'journal'];

// System > Event log: what happened to the host and who did what to it, as
// the server's journal keeps it (server-cpp/src/system/journal.cpp), newest first.
export const Events = ({ navigate }: { navigate: (tab: string) => void }) => {
  const { t, i18n } = useTranslation('translation', { keyPrefix: 'settings.events' });
  const timePreferences = useAtomValue(timePreferencesAtom);
  const [entries, setEntries] = useState<Entry[]>();
  const [kept, setKept] = useState(0);
  const [failed, setFailed] = useState(false);
  const [query, setQuery] = useState('');
  const [kind, setKind] = useState<string>('all');

  useEffect(() => {
    let disposed = false;
    const poll = async () => {
      try {
        const rsp = await http.request<{ entries: Entry[]; kept: number }>({
          method: 'get',
          url: '/api/vm/journal',
          params: { lang: i18n.language },
          timeout: 8000
        });
        if (disposed) return;
        if (rsp.code === 0) {
          setEntries(rsp.data.entries);
          setKept(rsp.data.kept);
        }
        setFailed(rsp.code !== 0);
      } catch {
        if (!disposed) setFailed(true);
      }
    };
    void poll();
    const stop = pollWhileVisible(() => void poll(), 10000);
    return () => {
      disposed = true;
      stop();
    };
  }, [i18n.language]);

  // The entries of the chosen group whose words contain the query.
  const shown = useMemo(() => {
    const words = query.trim().toLowerCase();
    return entries?.filter(
      (entry) =>
        (kind === 'all' || entry.kind === kind) &&
        (!words || `${entry.title}\n${entry.body}`.toLowerCase().includes(words))
    );
  }, [entries, kind, query]);
  const kinds = [...KINDS, ...new Set((entries ?? []).map((e) => e.kind))].filter(
    (k, i, all) => all.indexOf(k) === i
  );

  if (!entries && !failed) return <PageLoading />;

  return (
    <div className="flex flex-col gap-4">
      <p className="text-fg-muted m-0 text-sm">{t('description', { count: kept || 500 })}</p>
      {failed && <Alert type="error" title={t('failed')} showIcon />}
      {entries && entries.length > 0 && (
        <div className="flex flex-wrap gap-2">
          <Input.Search
            className="min-w-48 flex-1"
            allowClear
            aria-label={t('search')}
            placeholder={t('search')}
            value={query}
            onChange={(e) => setQuery(e.target.value)}
          />
          <Select
            className="min-w-40"
            aria-label={t('group')}
            value={kind}
            onChange={setKind}
            options={[
              { value: 'all', label: t('groups.all') },
              ...kinds.map((k) => ({ value: k, label: t(`groups.${k}`, { defaultValue: k }) }))
            ]}
          />
        </div>
      )}
      {entries?.length === 0 && <p className="text-fg-muted m-0 text-sm">{t('empty')}</p>}
      {entries && entries.length > 0 && shown?.length === 0 && (
        <p className="text-fg-muted m-0 text-sm">{t('noMatch')}</p>
      )}
      {shown && shown.length > 0 && (
        <ul className="m-0 flex list-none flex-col gap-2 p-0">
          {shown.map((entry) => (
            <li key={entry.seq} className="border-border flex flex-col gap-1 border-b pb-2">
              <div className="flex flex-wrap items-center gap-2">
                <StatusBadge tone={tones[entry.severity] ?? 'neutral'}>{entry.title}</StatusBadge>
                <span className="text-fg-muted text-xs">
                  {formatDeviceTime(new Date(entry.time).getTime(), timePreferences)}
                </span>
              </div>
              {entry.body && (
                <span className="text-sm break-words whitespace-pre-wrap">{entry.body}</span>
              )}
              {(entry.recording || entry.crash) && (
                <div className="flex flex-wrap gap-2">
                  {entry.recording && (
                    <Button size="small" onClick={() => navigate('video-recorder')}>
                      {t('recording')}
                    </Button>
                  )}
                  {entry.crash && (
                    <Link to={`/computer-log?crash=${encodeURIComponent(entry.crash)}`}>
                      <Button size="small" tabIndex={-1}>
                        {t('computerLog')}
                      </Button>
                    </Link>
                  )}
                </div>
              )}
            </li>
          ))}
        </ul>
      )}
    </div>
  );
};
