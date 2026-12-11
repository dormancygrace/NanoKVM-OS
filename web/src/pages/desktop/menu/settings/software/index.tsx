import { useCallback, useEffect, useRef, useState } from 'react';
import { Alert, Button, Input, Modal, Popconfirm, Spin, Tabs } from 'antd';
import { useAtomValue } from 'jotai';
import { RefreshCwIcon, SearchIcon, Trash2Icon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { formatDeviceTime } from '@/lib/date-time.ts';
import { http } from '@/lib/http';
import { showRequestError } from '@/lib/show-request-error.ts';
import { pollWhileVisible } from '@/lib/visible-poll.ts';
import { timePreferencesAtom } from '@/hooks/useDeviceTime.ts';
import { Panel } from '@/components/ui/settings.tsx';

import { IndexSchedule } from './index-schedule';
import styles from './mobile-tabs.module.css';

import '../../download-progress.css';

type Package = { name: string; version: string; removalBlocked?: string };
type PackageUpdate = { name: string; installed: string; available: string };
type Operation = {
  state: string;
  action?: string;
  package?: string;
  message?: string;
  log?: string;
};
type IndexStatus = {
  state: 'fresh' | 'stale' | 'missing';
  updatedAt?: number;
  ageSeconds?: number;
  repositories: number;
  cached: number;
};
type SoftwareState = { installed: Package[]; operation: Operation; indexes?: IndexStatus };

const protectedPackages = new Set([
  'apk-tools',
  'busybox',
  'musl',
  'openrc',
  'nanokvm-app',
  'nanokvm',
  'nanokvm-web',
  'nanokvm-base',
  'nanokvm-release',
  'nanokvm-kernel',
  'nanokvm-kmod',
  'nanokvm-firmware',
  'nanokvm-zlib',
  'nanokvm-musl',
  'nanokvm-openssl',
  'nanokvm-openssl3',
  'nanokvm-bootloader',
  'nanokvm-tpu'
]);

// Server actions with their own progress text (settings.software.operation.*).
const operationActions = new Set(['refresh', 'install', 'remove', 'upgrade']);

export const Software = () => {
  const { t, i18n } = useTranslation();
  const timePreferences = useAtomValue(timePreferencesAtom);
  const [state, setState] = useState<SoftwareState>();
  const [query, setQuery] = useState('');
  const [results, setResults] = useState<Package[]>([]);
  const [updates, setUpdates] = useState<PackageUpdate[]>([]);
  const [updatesLoading, setUpdatesLoading] = useState(false);
  const [loadError, setLoadError] = useState('');
  const [searchError, setSearchError] = useState('');
  const [updatesError, setUpdatesError] = useState('');
  const [activeTab, setActiveTab] = useState('available');
  const [searchedQuery, setSearchedQuery] = useState('');
  const [searching, setSearching] = useState(false);
  const [busy, setBusy] = useState(false);
  const [actionStarted, setActionStarted] = useState(false);
  const [pendingAction, setPendingAction] = useState<{ action: string; package: string }>();
  const [actionError, setActionError] = useState('');
  const [finishedOperations, setFinishedOperations] = useState(0);
  const [removal, setRemoval] = useState<{ name: string; preview: string }>();
  const summaryRequest = useRef<AbortController | null>(null);
  const searchGeneration = useRef(0);
  const awaitingCompletion = useRef(false);
  const operationGeneration = useRef(0);

  const working = busy || state?.operation.state === 'running';
  const currentAction = pendingAction?.action || state?.operation.action || '';
  const showOperation =
    state?.operation.state === 'running' ||
    (actionStarted &&
      (state?.operation.state === 'succeeded' || state?.operation.state === 'failed'));
  const refresh = useCallback(async () => {
    summaryRequest.current?.abort();
    const request = new AbortController();
    summaryRequest.current = request;
    const generation = operationGeneration.current;
    try {
      const rsp = await http.request<SoftwareState>({
        method: 'get',
        url: '/api/os/update/software',
        signal: request.signal
      });
      if (request.signal.aborted) return;
      if (rsp.code === 0) {
        if (generation === operationGeneration.current && rsp.data.operation?.state === 'running') {
          awaitingCompletion.current = true;
        }
        setState((current) =>
          current && generation !== operationGeneration.current
            ? { ...rsp.data, operation: current.operation, indexes: current.indexes }
            : rsp.data
        );
        setLoadError('');
      } else setLoadError(rsp.msg);
    } catch {
      if (!request.signal.aborted) setLoadError(t('settings.software.requestFailed'));
    }
  }, [t]);

  const refreshStatus = useCallback(async () => {
    const generation = operationGeneration.current;
    try {
      const rsp = await http.get<Omit<SoftwareState, 'installed'>>(
        '/api/os/update/software/status'
      );
      if (rsp.code !== 0 || generation !== operationGeneration.current) return;
      const nextOperation = rsp.data.operation;
      setState((current) =>
        current ? { ...current, operation: nextOperation, indexes: rsp.data.indexes } : current
      );
      if (nextOperation.state === 'running') {
        awaitingCompletion.current = true;
      } else if (awaitingCompletion.current) {
        awaitingCompletion.current = false;
        operationGeneration.current += 1;
        void refresh();
        setFinishedOperations((count) => count + 1);
      }
    } catch {
      // Status polling is passive. It must never interrupt the user with a toast.
    }
  }, [refresh]);

  useEffect(() => {
    void refresh();
    const stopPolling = pollWhileVisible(() => void refreshStatus(), 3000);
    return () => {
      stopPolling();
      summaryRequest.current?.abort();
      operationGeneration.current += 1;
    };
  }, [refresh, refreshStatus]);

  const run = async (action: string, name = '') => {
    if (working) return;
    setActionStarted(true);
    setActionError('');
    setPendingAction({ action, package: name });
    setBusy(true);
    try {
      const rsp = await http.post(`/api/os/update/software/${action}`, { name });
      if (rsp.code === 0) {
        // The helper can finish before the first poll observes it running.
        operationGeneration.current += 1;
        awaitingCompletion.current = true;
      } else setActionError(rsp.msg);
      await refreshStatus();
    } catch {
      setActionError(t('settings.software.requestFailed'));
    } finally {
      setBusy(false);
      setPendingAction(undefined);
    }
  };

  // The request of the search in flight: a newer search cancels it, and the
  // server then ends its apk scan instead of holding the apk lock.
  const searchRequest = useRef<AbortController | undefined>(undefined);
  const search = useCallback(
    async (term: string, generation: number) => {
      if (generation !== searchGeneration.current) return;
      searchRequest.current?.abort();
      const request = new AbortController();
      searchRequest.current = request;
      setSearching(true);
      try {
        const rsp = await http.request<{ packages: Package[] }>({
          method: 'get',
          url: '/api/os/update/software/search',
          params: { query: term },
          signal: request.signal
        });
        if (generation !== searchGeneration.current) return;
        if (rsp.code === 0) {
          setResults(rsp.data.packages || []);
          setSearchedQuery(term);
          setSearchError('');
        } else setSearchError(rsp.msg);
      } catch {
        // Cancelled by a newer search or by leaving the page: nothing to show.
        if (request.signal.aborted) return;
        if (generation === searchGeneration.current)
          setSearchError(t('settings.software.requestFailed'));
      } finally {
        if (!request.signal.aborted && generation === searchGeneration.current) setSearching(false);
      }
    },
    [t]
  );

  const searchNow = () => {
    const term = query.trim();
    const generation = ++searchGeneration.current;
    if (term.length < 2) {
      setResults([]);
      setSearchedQuery('');
      setSearchError('');
      setSearching(false);
      return;
    }
    void search(term, generation);
  };

  useEffect(() => {
    const term = query.trim();
    const generation = ++searchGeneration.current;
    if (term.length < 2) {
      setResults([]);
      setSearchedQuery('');
      setSearchError('');
      setSearching(false);
      return;
    }
    const timer = window.setTimeout(() => void search(term, generation), 700);
    return () => window.clearTimeout(timer);
  }, [query, search]);
  useEffect(() => () => searchRequest.current?.abort(), []);

  const previewRemoval = async (name: string) => {
    try {
      const rsp = await http.post<{ preview: string }>('/api/os/update/software/remove/preview', {
        name
      });
      if (rsp.code === 0) setRemoval({ name, preview: rsp.data.preview });
      else showRequestError(rsp);
    } catch (error) {
      showRequestError(error, 'settings.software.requestFailed');
    }
  };

  useEffect(() => {
    if (activeTab !== 'updates') return;
    const request = new AbortController();
    const loadUpdates = async () => {
      setUpdatesLoading(true);
      try {
        const rsp = await http.request<{ updates: PackageUpdate[] }>({
          method: 'get',
          url: '/api/os/update/software/updates',
          signal: request.signal
        });
        if (request.signal.aborted) return;
        if (rsp.code === 0) {
          setUpdates(rsp.data.updates || []);
          setUpdatesError('');
        } else setUpdatesError(rsp.msg);
      } catch {
        if (!request.signal.aborted) setUpdatesError(t('settings.software.requestFailed'));
      } finally {
        if (!request.signal.aborted) setUpdatesLoading(false);
      }
    };
    void loadUpdates();
    return () => request.abort();
  }, [activeTab, finishedOperations, t]);

  const indexWarning =
    state?.indexes?.state === 'missing' ? (
      <Alert type="warning" showIcon message={t('settings.software.indexMissing')} />
    ) : state?.indexes?.state === 'stale' ? (
      <Alert
        type="warning"
        showIcon
        message={t('settings.software.indexStale', {
          updated: state.indexes.updatedAt
            ? formatDeviceTime(state.indexes.updatedAt * 1000, timePreferences, i18n.language, true)
            : t('settings.software.indexUnknown')
        })}
      />
    ) : null;

  const tabs = [
    {
      key: 'available',
      label: t('settings.software.available'),
      children: (
        <Panel className="space-y-3">
          {searchError && <Alert type="error" showIcon message={searchError} />}
          <Input
            value={query}
            maxLength={128}
            onChange={(event) => setQuery(event.target.value.toLowerCase())}
            onPressEnter={searchNow}
            placeholder={t('settings.software.searchPlaceholder')}
            suffix={
              <Button
                type="text"
                size="small"
                aria-label={t('settings.software.search')}
                icon={<SearchIcon size={14} />}
                loading={searching}
                onClick={searchNow}
              />
            }
          />
          <div className="divide-line max-h-80 divide-y overflow-auto pr-3">
            {results.map((pkg) => (
              <div className="flex items-center justify-between gap-3 py-2 text-sm" key={pkg.name}>
                <span className="min-w-0 truncate">
                  {pkg.name} <span className="text-fg-muted">{pkg.version}</span>
                </span>
                <Button
                  size="small"
                  type="primary"
                  disabled={working}
                  onClick={() => void run('install', pkg.name)}
                >
                  {t('settings.software.install')}
                </Button>
              </div>
            ))}
            {query.trim() !== '' &&
              searchedQuery === query.trim() &&
              !searching &&
              results.length === 0 && (
                <p className="text-fg-muted m-0 py-2 text-sm">{t('settings.software.noResults')}</p>
              )}
          </div>
        </Panel>
      )
    },
    {
      key: 'installed',
      label: t('settings.software.installed'),
      children: (
        <Panel className="space-y-3">
          {loadError && <Alert type="error" showIcon message={loadError} />}
          <div className="flex items-center gap-2 font-medium">
            {t('settings.software.installed')} {!state && <Spin size="small" />}
          </div>
          <div className="divide-line max-h-96 divide-y overflow-auto pr-3">
            {state?.installed.map((pkg) => (
              <div className="flex items-center justify-between gap-3 py-2 text-sm" key={pkg.name}>
                <span className="min-w-0 truncate">
                  {pkg.name} <span className="text-fg-muted">{pkg.version}</span>
                </span>
                {!pkg.removalBlocked && !protectedPackages.has(pkg.name) && (
                  <Button
                    size="small"
                    danger
                    icon={<Trash2Icon size={14} />}
                    disabled={working}
                    onClick={() => void previewRemoval(pkg.name)}
                  >
                    {t('settings.software.remove')}
                  </Button>
                )}
              </div>
            ))}
          </div>
        </Panel>
      )
    },
    {
      key: 'updates',
      label: t('settings.software.updatesTab'),
      children: (
        <div className="space-y-4">
          {updatesError && <Alert type="error" showIcon message={updatesError} />}
          <Panel className="space-y-3">
            <div className="flex items-center justify-between gap-3 font-medium">
              <span>{t('settings.software.updateAvailable')}</span>
              {updatesLoading && <Spin size="small" />}
            </div>
            <div className="divide-line max-h-80 divide-y overflow-auto pr-3">
              {updates.map((pkg) => (
                <div
                  className="flex items-center justify-between gap-3 py-2 text-sm"
                  key={pkg.name}
                >
                  <span className="min-w-0 truncate">{pkg.name}</span>
                  <span className="text-fg-muted shrink-0 text-xs">
                    {pkg.installed} → {pkg.available}
                  </span>
                </div>
              ))}
              {!updatesLoading && updates.length === 0 && (
                <p className="text-fg-muted m-0 py-2 text-sm">{t('settings.software.upToDate')}</p>
              )}
            </div>
          </Panel>
          <Popconfirm
            title={t('settings.software.upgradeConfirm')}
            onConfirm={() => run('upgrade')}
            disabled={working || updates.length === 0}
          >
            <Button type="primary" disabled={working || updates.length === 0}>
              {t('settings.software.upgrade')}
            </Button>
          </Popconfirm>
        </div>
      )
    }
  ];

  return (
    <div className="space-y-6">
      <p className="text-fg-muted mt-0 text-sm">{t('settings.software.description')}</p>
      <IndexSchedule />
      {indexWarning}
      {actionError && <Alert type="error" showIcon message={actionError} />}
      {working ? (
        <div className="space-y-2" aria-busy="true">
          <div role="status" className="text-fg text-sm">
            {operationActions.has(currentAction)
              ? t(`settings.software.operation.${currentAction}`, {
                  package: pendingAction?.package || state?.operation.package || ''
                })
              : t('settings.software.started')}
          </div>
          <div
            role="progressbar"
            aria-label={t('settings.software.started')}
            className="bg-surface-raised h-2 w-full overflow-hidden rounded-full"
          >
            <div className="download-progress-fill download-indeterminate" />
          </div>
        </div>
      ) : showOperation && !actionError ? (
        state?.operation.state === 'failed' ? (
          <Alert
            type="error"
            showIcon
            message={state.operation.message || t('settings.software.failed')}
          />
        ) : state?.operation.state === 'succeeded' ? (
          <Alert type="success" showIcon message={t('settings.software.succeeded')} />
        ) : null
      ) : null}
      <Tabs
        className={styles.tabs}
        activeKey={activeTab}
        onChange={setActiveTab}
        items={tabs}
        tabBarExtraContent={
          <Button
            size="small"
            icon={<RefreshCwIcon size={14} />}
            disabled={working}
            onClick={() => run('refresh')}
          >
            {t('settings.software.refresh')}
          </Button>
        }
      />
      {showOperation && state?.operation.log && (
        <pre className="border-line bg-shade/30 m-0 max-h-48 overflow-auto rounded-lg border p-3 text-xs whitespace-pre-wrap">
          {state.operation.log}
        </pre>
      )}
      <Modal
        open={Boolean(removal)}
        title={t('settings.software.removeTitle', { package: removal?.name })}
        okText={t('settings.software.remove')}
        okButtonProps={{ danger: true, loading: busy }}
        onCancel={() => setRemoval(undefined)}
        onOk={() => {
          if (removal) void run('remove', removal.name);
          setRemoval(undefined);
        }}
      >
        <p>{t('settings.software.removeDescription')}</p>
        <pre className="border-line bg-shade/30 max-h-64 overflow-auto rounded-lg border p-3 text-xs whitespace-pre-wrap">
          {removal?.preview}
        </pre>
      </Modal>
    </div>
  );
};
