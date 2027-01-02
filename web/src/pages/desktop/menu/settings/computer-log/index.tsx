import { useCallback, useEffect, useRef, useState } from 'react';
import { Alert, Button, Input, InputNumber, Popconfirm, Select, Switch } from 'antd';
import { useAtomValue } from 'jotai';
import { CopyIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';
import { Link } from 'react-router-dom';

import {
  computerLogFile,
  deleteSavedComputerLog,
  getComputerLogSettings,
  setComputerLogSettings,
  type ComputerLogMode,
  type ComputerLogSettings,
  type ComputerLogStatus,
  type SavedComputerLog
} from '@/api/computer-log.ts';
import { writeClipboardText } from '@/lib/clipboard.ts';
import { netconsoleCommands, rsyslogCommands, type LogTarget } from '@/lib/computer-log.ts';
import { formatDeviceTime } from '@/lib/date-time.ts';
import { showRequestError } from '@/lib/show-request-error.ts';
import { pollWhileVisible } from '@/lib/visible-poll.ts';
import { timePreferencesAtom } from '@/hooks/useDeviceTime.ts';
import { PageLoading } from '@/components/ui/page-loading.tsx';
import {
  Fold,
  IconButton,
  Panel,
  SettingRow,
  SettingsSection,
  StatusBadge
} from '@/components/ui/settings.tsx';
import { settingsPath } from '@/pages/overview/paths.ts';

const modes: ComputerLogMode[] = ['off', 'agent', 'network', 'both'];
const agentTone = {
  ok: 'success',
  waiting: 'neutral',
  limited: 'warning',
  old: 'warning',
  unavailable: 'danger'
} as const;
const senderList = (text: string) => text.split(/[\s,;]+/).filter(Boolean);

const Commands = ({ text, title }: { text: string; title: string }) => {
  const { t } = useTranslation('translation', { keyPrefix: 'settings.computerLog' });
  const [copied, setCopied] = useState(false);
  return (
    <div className="space-y-1">
      <div className="flex items-center justify-between gap-2">
        <span className="text-fg text-sm">{title}</span>
        <IconButton
          label={t(copied ? 'copied' : 'copy')}
          icon={<CopyIcon size={16} />}
          onClick={() => {
            void writeClipboardText(text).then(() => {
              setCopied(true);
              window.setTimeout(() => setCopied(false), 1500);
            });
          }}
        />
      </div>
      <pre className="border-line bg-shade/30 m-0 overflow-x-auto rounded-lg border p-3 font-mono text-xs leading-5">
        {text}
      </pre>
    </div>
  );
};

const SavedRow = ({
  saved,
  busy,
  onDelete
}: {
  saved: SavedComputerLog;
  busy: boolean;
  onDelete: () => void;
}) => {
  const { t, i18n } = useTranslation('translation', { keyPrefix: 'settings.computerLog' });
  const time = useAtomValue(timePreferencesAtom);
  return (
    <div className="border-line flex flex-wrap items-center justify-between gap-3 border-b px-4 py-3 last:border-b-0">
      <div className="min-w-0">
        <div className="text-fg-strong text-sm">{t(`crashes.${saved.kind}`)}</div>
        <div className="text-fg-muted text-xs">
          {formatDeviceTime(saved.time, time, i18n.language, true)} ·{' '}
          {Math.ceil(saved.bytes / 1024)} KiB
        </div>
      </div>
      <div className="flex flex-wrap items-center gap-2">
        <Link to={`/computer-log?crash=${saved.id}`}>{t('open')}</Link>
        <Button href={computerLogFile(saved.id)} download>
          {t('download')}
        </Button>
        <Popconfirm
          title={t('deleteConfirm')}
          okText={t('delete')}
          okButtonProps={{ danger: true }}
          onConfirm={onDelete}
        >
          <Button danger loading={busy}>
            {t('delete')}
          </Button>
        </Popconfirm>
      </div>
    </div>
  );
};

// Computer > Computer log: whether and from whom the NanoKVM takes the
// computer's own log (docs/COMPUTER-LOG.md), and what to run on the computer.
export const ComputerLogSettingsPage = () => {
  const { t } = useTranslation('translation', { keyPrefix: 'settings.computerLog' });
  const levels = useTranslation('translation', { keyPrefix: 'computerLog' }).t;
  const [status, setStatus] = useState<ComputerLogStatus>();
  const [failed, setFailed] = useState(false);
  const [saving, setSaving] = useState(false);
  const [port, setPort] = useState<number | null>(null);
  const [senders, setSenders] = useState('');
  const [chosen, setChosen] = useState<string>();
  // An answer asked for before a change does not undo it on the page.
  const generation = useRef(0);

  const read = useCallback(async () => {
    const asked = generation.current;
    try {
      const rsp = await getComputerLogSettings();
      if (asked !== generation.current) return;
      if (rsp.code === 0) setStatus(rsp.data);
      setFailed(rsp.code !== 0);
    } catch {
      if (asked === generation.current) setFailed(true);
    }
  }, []);

  useEffect(() => {
    void read();
    const stop = pollWhileVisible(() => void read(), 5000);
    return stop;
  }, [read]);

  const savedPort = status?.port;
  const savedSenders = status?.senders.join('\n');
  useEffect(() => setPort(savedPort ?? null), [savedPort]);
  useEffect(() => setSenders(savedSenders ?? ''), [savedSenders]);

  if (!status)
    return failed ? <Alert type="error" showIcon title={t('failed')} /> : <PageLoading />;

  const send = async (request: ReturnType<typeof setComputerLogSettings>) => {
    generation.current++;
    setSaving(true);
    try {
      const rsp = await request;
      if (rsp.code === 0) setStatus(rsp.data);
      else showRequestError(rsp);
    } catch (error) {
      showRequestError(error);
    } finally {
      generation.current++;
      setSaving(false);
    }
  };

  const save = (change: Partial<ComputerLogSettings>) => {
    const { mode, level, port, senders, usb, save } = status;
    return send(setComputerLogSettings({ mode, level, port, senders, usb, save, ...change }));
  };

  const on = status.mode !== 'off';
  const byAgent = status.mode === 'agent' || status.mode === 'both';
  const byNetwork = status.mode === 'network' || status.mode === 'both';
  const { counts } = status;
  const addresses = status.addresses.filter((item) => item.interface !== 'usb0' || status.usb);
  // The one this page was opened at is the likeliest to reach from the computer too.
  const target =
    addresses.find((item) => item.address === chosen) ??
    addresses.find((item) => item.address === window.location.hostname) ??
    addresses[0];
  const logTarget: LogTarget | undefined = target && { ...target, port: status.port };

  return (
    <div className="space-y-6">
      <p className="text-fg-muted m-0 text-sm">{t('about')}</p>
      <SettingsSection>
        <SettingRow label={t('mode')} htmlFor="computer-log-mode" description={t('modeHint')}>
          <Select
            id="computer-log-mode"
            className="min-w-48"
            value={status.mode}
            loading={saving}
            disabled={saving}
            onChange={(mode) => void save({ mode })}
            options={modes.map((value) => ({ value, label: t(`modes.${value}`) }))}
          />
        </SettingRow>
        {on && (
          <SettingRow label={t('level')} htmlFor="computer-log-level" description={t('levelHint')}>
            <Select
              id="computer-log-level"
              className="min-w-48"
              value={status.level}
              disabled={saving}
              onChange={(level) => void save({ level })}
              options={[3, 4, 5, 6, 7].map((value) => ({
                value,
                label:
                  value === 7
                    ? levels('allLevels')
                    : levels('atLeast', { level: levels(`levels.${value}`) })
              }))}
            />
          </SettingRow>
        )}
        {on && (
          <SettingRow label={t('saving')} htmlFor="computer-log-save" description={t('savingHint')}>
            <Switch
              id="computer-log-save"
              checked={status.save}
              disabled={saving}
              onChange={(value) => void save({ save: value })}
            />
          </SettingRow>
        )}
        {on && status.save && !status.canDetect && (
          <p className="text-fg-muted m-0 text-xs">
            {t('cannotDetect')}{' '}
            <Link to={settingsPath('ai-screen-text')}>{t('openScreenText')}</Link>
          </p>
        )}
        {status.saveError && (
          <Alert type="error" showIcon title={t('notSaved', { reason: status.saveError })} />
        )}
        <div className="flex flex-wrap items-center gap-x-4 gap-y-2 text-sm">
          {byAgent && (
            <StatusBadge tone={agentTone[status.agent]}>{t(`agent.${status.agent}`)}</StatusBadge>
          )}
          {byNetwork && (
            <StatusBadge tone={status.listening ? 'success' : 'danger'}>
              {t(status.listening ? 'listening' : 'notListening')}
            </StatusBadge>
          )}
          {on && (
            <span className="text-fg-muted text-xs">
              {t('counts', { received: counts.received, unimportant: counts.unimportant })}
            </span>
          )}
          <Link to="/computer-log">{t('open')}</Link>
        </div>
        {byAgent && status.agent !== 'ok' && (
          <p className="text-fg-muted m-0 text-xs">
            {t(`agentHint.${status.agent}`)}{' '}
            <Link to={settingsPath('computer-agent')}>NanoKVM OS Agent</Link>
          </p>
        )}
        {status.mode === 'both' && <p className="text-fg-muted m-0 text-xs">{t('bothHint')}</p>}
        {status.error && <Alert type="error" showIcon title={status.error} />}
      </SettingsSection>

      {status.saved.length > 0 && (
        <SettingsSection title={t('saved')} description={t('savedHint')}>
          <Panel flush>
            {status.saved.map((saved) => (
              <SavedRow
                key={saved.id}
                saved={saved}
                busy={saving}
                onDelete={() => void send(deleteSavedComputerLog(saved.id))}
              />
            ))}
          </Panel>
        </SettingsSection>
      )}

      {byNetwork && (
        <SettingsSection title={t('reception')}>
          <SettingRow label={t('senders')} stacked description={t('sendersHint')}>
            <div className="space-y-2">
              <Input.TextArea
                aria-label={t('senders')}
                className="font-mono"
                autoSize={{ minRows: 2, maxRows: 8 }}
                spellCheck={false}
                placeholder={'192.168.1.20\n192.168.1.0/24'}
                value={senders}
                onChange={(event) => setSenders(event.target.value)}
              />
              {senderList(senders).join('\n') !== savedSenders && (
                <Button
                  size="small"
                  loading={saving}
                  onClick={() => void save({ senders: senderList(senders) })}
                >
                  {t('save')}
                </Button>
              )}
            </div>
          </SettingRow>
          <SettingRow label={t('usb')} htmlFor="computer-log-usb" description={t('usbHint')}>
            <Switch
              id="computer-log-usb"
              checked={status.usb}
              disabled={saving}
              onChange={(usb) => void save({ usb })}
            />
          </SettingRow>
          <SettingRow label={t('port')} htmlFor="computer-log-port" description={t('portHint')}>
            <div className="flex items-center gap-2">
              <InputNumber
                id="computer-log-port"
                min={1}
                max={65535}
                precision={0}
                value={port}
                onChange={setPort}
              />
              {port !== null && port !== status.port && (
                <Button size="small" loading={saving} onClick={() => void save({ port })}>
                  {t('save')}
                </Button>
              )}
            </div>
          </SettingRow>
          {status.senders.length === 0 && !status.usb && (
            <Alert type="warning" showIcon title={t('nobody')} />
          )}
          {counts.refused > 0 && (
            <Alert
              type="warning"
              showIcon
              title={t('refused', { address: counts.refusedFrom, count: counts.refused })}
              action={
                !status.senders.includes(counts.refusedFrom) && (
                  <Button
                    size="small"
                    loading={saving}
                    onClick={() => void save({ senders: [...status.senders, counts.refusedFrom] })}
                  >
                    {t('allow')}
                  </Button>
                )
              }
            />
          )}
        </SettingsSection>
      )}

      {byNetwork && logTarget && (
        <SettingsSection title={t('setup')} description={t('setupHint')}>
          <SettingRow label={t('address')} htmlFor="computer-log-address">
            <Select
              id="computer-log-address"
              className="min-w-56"
              value={target?.address}
              onChange={setChosen}
              options={addresses.map((item) => ({
                value: item.address,
                label: `${item.address} (${item.interface})`
              }))}
            />
          </SettingRow>
          <Fold title={t('rsyslog')}>
            <p className="text-fg-muted m-0 text-xs">{t('rsyslogHint')}</p>
            <Commands title="rsyslog" text={rsyslogCommands(logTarget, status.level)} />
          </Fold>
          <Fold title={t('netconsole')}>
            <p className="text-fg-muted m-0 text-xs">{t('netconsoleHint')}</p>
            {logTarget.mac ? (
              <Commands title="netconsole" text={netconsoleCommands(logTarget)} />
            ) : (
              <p className="text-warning m-0 text-xs">{t('netconsoleAddress')}</p>
            )}
          </Fold>
          <p className="text-fg-muted m-0 text-xs">{t('otherSystems')}</p>
        </SettingsSection>
      )}
      <p className="text-fg-muted m-0 text-xs">
        {t('security')}
        {byNetwork && ` ${t('networkSecurity')}`}
      </p>
    </div>
  );
};
