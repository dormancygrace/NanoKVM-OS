import { useCallback, useEffect, useRef, useState } from 'react';
import { Alert, Button, Popconfirm, Progress, Select, Switch } from 'antd';
import { useTranslation } from 'react-i18next';

import {
  getRecorder,
  recorderDownloadUrl,
  setRecorder,
  type RecorderClip,
  type RecorderStatus
} from '@/api/stream.ts';
import { requestErrorText } from '@/lib/request-error.ts';
import { pollWhileVisible } from '@/lib/visible-poll.ts';
import { Panel, SettingRow, SettingsSection, StatusBadge } from '@/components/ui/settings.tsx';

const mib = (bytes: number) => Math.round(bytes / 1048576);

const twoDigits = (value: number) => String(value).padStart(2, '0');
function duration(ms: number) {
  const seconds = Math.max(1, Math.round(ms / 1000));
  const hours = Math.floor(seconds / 3600);
  const minutes = Math.floor(seconds / 60) % 60;
  const rest = `${twoDigits(minutes)}:${twoDigits(seconds % 60)}`;
  return hours > 0 ? `${hours}:${rest}` : rest;
}

const codecNames = { h264: 'H.264', h265: 'H.265' } as const;
const lastMinutes = [2, 10, 30];

// Video > Recorder: the last minutes of the screen in the device's memory,
// to be downloaded after something happened.
export const RecorderPage = () => {
  const { t } = useTranslation('translation', { keyPrefix: 'videoSettings.recorder' });
  const [status, setStatus] = useState<RecorderStatus>();
  const [saving, setSaving] = useState(false);
  const [error, setError] = useState<string | null>(null);
  const [minutes, setMinutes] = useState(0);
  // A poll that was on its way when a change was made shows the state before it.
  const changes = useRef(0);

  const read = useCallback(() => {
    const change = changes.current;
    getRecorder()
      .then((rsp) => {
        if (rsp.code === 0 && change === changes.current) setStatus(rsp.data);
      })
      .catch(() => {
        /* the last status stays on the page */
      });
  }, []);

  useEffect(() => {
    read();
    return pollWhileVisible(read, 3000);
  }, [read]);

  const save = (change: Parameters<typeof setRecorder>[0]) => {
    changes.current++;
    setSaving(true);
    setRecorder(change)
      .then((rsp) => {
        if (rsp.code !== 0) return setError(requestErrorText(rsp, t('failed')));
        setError(null);
        setStatus(rsp.data);
      })
      .catch((err: unknown) => setError(requestErrorText(err, t('failed'))))
      .finally(() => {
        changes.current++;
        setSaving(false);
      });
  };

  if (!status) return null;

  const clips = [...status.clips].reverse();
  return (
    <div className="space-y-6">
      <SettingsSection description={t('description')}>
        <SettingRow label={t('enable')} description={t('enableHint')} htmlFor="recorder-enable">
          <Switch
            id="recorder-enable"
            checked={status.enabled}
            loading={saving}
            onChange={(enabled) => save({ enabled })}
          />
        </SettingRow>
        {status.enabled && (
          <SettingRow label={t('memory')} description={t('memoryHint')}>
            <div className="w-40">
              <Progress
                aria-label={t('memory')}
                percent={status.limit > 0 ? (100 * status.used) / status.limit : 0}
                showInfo={false}
                size="small"
              />
              <div className="text-fg-muted text-xs">
                {t('memoryValue', { used: mib(status.used), limit: mib(status.limit) })}
              </div>
            </div>
          </SettingRow>
        )}
        {status.enabled && (
          <SettingRow label={t('hold')} description={t('holdHint')}>
            <Button loading={saving} onClick={() => save({ held: !status.held })}>
              {t(status.held ? 'resume' : 'stop')}
            </Button>
          </SettingRow>
        )}
      </SettingsSection>

      {error && <Alert type="error" showIcon message={error} />}
      {status.enabled && status.error && <Alert type="warning" showIcon message={status.error} />}

      {status.enabled && (
        <SettingsSection
          title={t('clips')}
          description={t('clipsHint')}
          actions={
            status.state !== 'off' && (
              <StatusBadge
                tone={
                  status.state === 'recording'
                    ? 'success'
                    : status.state === 'held'
                      ? 'warning'
                      : 'neutral'
                }
              >
                {t(status.state)}
              </StatusBadge>
            )
          }
        >
          {clips.length === 0 ? (
            <Panel>
              <p className="text-fg-muted m-0 text-sm">{t('empty')}</p>
            </Panel>
          ) : (
            <>
              <Panel flush>
                {clips.map((clip) => (
                  <ClipRow key={clip.id} clip={clip} seconds={minutes * 60} />
                ))}
              </Panel>
              <div className="flex flex-wrap items-center justify-between gap-3 pt-3">
                <Select
                  aria-label={t('range')}
                  className="min-w-44"
                  value={minutes}
                  onChange={setMinutes}
                  options={[
                    { value: 0, label: t('all') },
                    ...lastMinutes.map((value) => ({
                      value,
                      label: t('lastMinutes', { minutes: value })
                    }))
                  ]}
                />
                <Popconfirm
                  title={t('clearConfirm')}
                  okText={t('clear')}
                  okButtonProps={{ danger: true }}
                  onConfirm={() => save({ clear: true })}
                >
                  <Button danger loading={saving}>
                    {t('clear')}
                  </Button>
                </Popconfirm>
              </div>
            </>
          )}
        </SettingsSection>
      )}
    </div>
  );
};

const ClipRow = ({ clip, seconds }: { clip: RecorderClip; seconds: number }) => {
  const { t, i18n } = useTranslation('translation', { keyPrefix: 'videoSettings.recorder' });
  const locale = i18n.language.replace('_', '-');
  const start = new Date(clip.start).toLocaleString(locale, {
    dateStyle: 'medium',
    timeStyle: 'medium'
  });
  const end = new Date(clip.end).toLocaleTimeString(locale, { timeStyle: 'medium' });
  return (
    <div className="border-line flex flex-wrap items-center justify-between gap-3 border-b px-4 py-3 last:border-b-0">
      <div className="min-w-0">
        <div className="text-fg-strong text-sm">
          {start} – {end}
        </div>
        <div className="text-fg-muted text-xs">
          {[
            duration(clip.end - clip.start),
            `${clip.width}×${clip.height}`,
            codecNames[clip.codec],
            `${(clip.bytes / 1048576).toFixed(1)} MiB`
          ].join(' · ')}
        </div>
      </div>
      <Button href={recorderDownloadUrl(clip.id, seconds)} download>
        {t('download')}
      </Button>
    </div>
  );
};
