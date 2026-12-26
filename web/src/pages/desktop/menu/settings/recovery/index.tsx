import { useEffect, useRef, useState } from 'react';
import { Alert, Button, Checkbox, Input, Modal, Radio } from 'antd';
import { FileUpIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { getHostname } from '@/api/vm';
import { http } from '@/lib/http';
import { PageLoading } from '@/components/ui/page-loading.tsx';
import { Panel } from '@/components/ui/settings';
import { PanelTitle } from '@/components/ui/settings.tsx';

type Options = {
  action: 'restore' | 'reset';
  mode: 'migrate' | 'device';
  keepUsers: boolean;
  keepApps: boolean;
};
type Preview = {
  token: string;
  changed: string[];
  skipped: string[];
  removePackages: string[];
  packages: string[];
  version: string;
};
// What a request says; the archive, when there is one, goes beside it as a file.
type Request = { password: string; archivePassword: string; options: Options; token?: string };
const maxArchive = 4 * 1024 * 1024;
const backupNameSuffix = '-settings';
const defaultBackupName = 'NanoKVM' + backupNameSuffix;
const maxBackupNameLength = 80;

function backupNameStem(name: string, maxLength = maxBackupNameLength) {
  return name
    .trim()
    .slice(0, maxLength)
    .replace(/[<>:"/\\|?*\p{Cc}]/gu, '-')
    .trim()
    .replace(/[.\s]+$/, '');
}

function backupFilename(name: string | undefined, suggested: string) {
  const stem = name && backupNameStem(name.trim().replace(/(?:\.nkos)+$/i, ''));
  const base = stem || suggested;
  const reserved = /^(?:con|prn|aux|nul|com[1-9¹²³]|lpt[1-9¹²³])(?:\.|$)/i.test(base);
  return (reserved ? '_' + base : base) + '.nkos';
}
// The server's limits in UTF-8 bytes: it refuses a shorter password, and the
// page warns about one under the recommended length.
const minBackupPassword = 6;
const recommendedBackupPassword = 12;
const maxBackupPassword = 256;
const plainMagic = 'NKOSPLAIN1\n';
const byteLength = (s: string) => new TextEncoder().encode(s).length;

// Whether a chosen file is an unencrypted archive, by its first bytes (the
// server tells the two kinds apart the same way).
async function isPlainArchive(file: File) {
  const head = new Uint8Array(await file.slice(0, plainMagic.length).arrayBuffer());
  return new TextDecoder().decode(head) === plainMagic;
}

const options = { timeout: 180000, sensitive: true };

// With an archive the request is a form: its fields as JSON in one part, the
// file as its bytes in another. asFile false: the server is one from before
// the archive travelled as a file (this web package can be installed next to
// one), and takes it as base64 in the JSON.
async function call<T>(action: string, data: object, archive?: Blob, asFile = true) {
  let body: unknown = data;
  if (archive && asFile) {
    const form = new FormData();
    form.append('request', JSON.stringify(data));
    form.append('archive', archive, 'NanoKVM-settings.nkos');
    body = form;
  } else if (archive) {
    const bytes = new Uint8Array(await archive.arrayBuffer());
    let binary = '';
    for (let i = 0; i < bytes.length; i += 8192)
      binary += String.fromCharCode(...bytes.subarray(i, i + 8192));
    body = { ...data, archive: btoa(binary) };
  }
  const response = await http.post<T>(`/api/system/recovery/${action}`, body, options);
  if (response.code !== 0) throw new Error(response.msg);
  return response.data;
}

// The exported settings as a file: the answer is the file itself, or JSON
// that says why there is none.
async function exported(data: unknown) {
  const answer = await http.request({
    method: 'post',
    url: '/api/system/recovery/export',
    data,
    responseType: 'blob',
    headers: { Accept: 'application/octet-stream, application/json;q=0.9' },
    ...options
  });
  if (!answer.type.includes('json')) return answer;
  const body = JSON.parse(await answer.text()) as {
    code?: number;
    msg?: string;
    data?: { archive?: unknown };
  };
  // (a server from before the file travelled as bytes answers a successful
  // export in JSON, with the archive as base64)
  const legacy = body.code === 0 ? body.data?.archive : undefined;
  if (typeof legacy !== 'string' || !legacy) throw new Error(body.msg);
  const bytes = Uint8Array.from(atob(legacy), (c) => c.charCodeAt(0));
  return new Blob([bytes], { type: 'application/octet-stream' });
}

// What the administrator password confirms: every action asks for it when
// it starts, not before one is chosen.
type Ask = {
  title: string;
  okText: string;
  danger?: boolean;
  run: (password: string) => Promise<void>;
};

// System > Backup & reset: export the settings, restore them from a file,
// or reset them. Restore and reset show what will change before applying.
export const Recovery = () => {
  const { t } = useTranslation();
  const label = (key: string) => t(`settings.recovery.${key}`);
  const [backupPassword, setBackupPassword] = useState('');
  const [suggestedBackupName, setSuggestedBackupName] = useState(defaultBackupName);
  const [backupName, setBackupName] = useState<string>();
  const [archivePassword, setArchivePassword] = useState('');
  // Encrypted unless the administrator turns it off.
  const [encrypt, setEncrypt] = useState(true);
  const [file, setFile] = useState<File>();
  const [plainFile, setPlainFile] = useState(false);
  const [fileError, setFileError] = useState('');
  const fileInput = useRef<HTMLInputElement>(null);
  const [mode, setMode] = useState<Options['mode']>('migrate');
  const [keepUsers, setKeepUsers] = useState(true);
  const [keepApps, setKeepApps] = useState(true);
  const [ask, setAsk] = useState<Ask>();
  const [adminPassword, setAdminPassword] = useState('');
  const [preview, setPreview] = useState<{ data: Preview; request: Request; archive?: File }>();
  const [checked, setChecked] = useState(false);
  const [available, setAvailable] = useState(false);
  // The server takes the archive as a file (it says so); an older one does not.
  const [archiveFile, setArchiveFile] = useState(false);
  const [pending, setPending] = useState(false);
  const [loaded, setLoaded] = useState(false);
  const [busy, setBusy] = useState(false);
  const [loadError, setLoadError] = useState('');
  const [error, setError] = useState('');
  const [status, setStatus] = useState('');

  useEffect(() => {
    let active = true;
    getHostname()
      .then(({ code, data }) => {
        if (active && code === 0 && data?.hostname) {
          const hostname = backupNameStem(
            data.hostname,
            maxBackupNameLength - backupNameSuffix.length
          );
          if (hostname) setSuggestedBackupName(hostname + backupNameSuffix);
        }
      })
      .catch(() => {});
    http
      .get<{
        available: boolean;
        archiveFile?: boolean;
        status: { state: string; message?: string };
      }>('/api/system/recovery')
      .then((r) => {
        if (!active) return;
        if (r.code !== 0) throw new Error(r.msg);
        setAvailable(r.data.available);
        setArchiveFile(r.data.archiveFile === true);
        setPending(r.data.status.state === 'pending');
        setStatus(r.data.status.message || '');
        setLoaded(true);
      })
      .catch((e: Error) => {
        if (active) setLoadError(e.message);
      });
    return () => {
      active = false;
    };
  }, []);

  // The last dialog's texts stay while it fades out after closing.
  const shown = useRef<Ask>(undefined);
  function start(next: Ask) {
    setError('');
    setAdminPassword('');
    shown.current = next;
    setAsk(next);
  }
  // A typed but unused password does not stay in the page.
  function closeAsk() {
    setAsk(undefined);
    setAdminPassword('');
  }
  async function confirmAsk() {
    if (!ask || !adminPassword || busy) return;
    setBusy(true);
    setError('');
    try {
      await ask.run(adminPassword);
      closeAsk();
    } catch (e) {
      setError(e instanceof Error ? e.message : String(e));
    } finally {
      setBusy(false);
    }
  }

  async function download(password: string) {
    const archive = await exported(
      encrypt
        ? { password, archivePassword: backupPassword }
        : { password, archivePassword: '', unencrypted: true }
    );
    const url = URL.createObjectURL(archive);
    const anchor = document.createElement('a');
    anchor.href = url;
    anchor.download = backupFilename(backupName, suggestedBackupName);
    anchor.click();
    setTimeout(() => URL.revokeObjectURL(url), 1000);
  }
  async function selectArchive(input: HTMLInputElement) {
    const chosen = input.files?.[0];
    setFile(undefined);
    setPlainFile(false);
    setFileError('');
    if (!chosen) return;
    try {
      const plain = await isPlainArchive(chosen);
      // A slow read can finish after the user has picked a different file.
      if (input.files?.[0] !== chosen) return;
      setPlainFile(plain);
      setFile(chosen);
    } catch (e) {
      if (input.files?.[0] !== chosen) return;
      input.value = '';
      setFileError(e instanceof Error ? e.message : String(e));
    }
  }
  async function inspect(action: Options['action'], password: string) {
    let archive: File | undefined;
    if (action === 'restore') {
      if (!file || file.size > maxArchive) throw new Error(label('fileLimit'));
      archive = file;
    }
    const request: Request = {
      password,
      archivePassword: action === 'restore' && !plainFile ? archivePassword : '',
      options: { action, mode, keepUsers, keepApps }
    };
    const data = await call<Preview>('preview', request, archive, archiveFile);
    setChecked(false);
    setPreview({ data, request, archive });
  }
  async function apply() {
    if (!preview || !checked) return;
    setBusy(true);
    setError('');
    try {
      await call(
        'apply',
        { ...preview.request, token: preview.data.token },
        preview.archive,
        archiveFile
      );
      setPreview(undefined);
      setBackupPassword('');
      setArchivePassword('');
      setPending(true);
      setStatus(label('rebooting'));
    } catch (e) {
      setError(e instanceof Error ? e.message : String(e));
    } finally {
      setBusy(false);
    }
  }

  if (!loaded)
    return loadError ? <Alert type="error" showIcon title={loadError} /> : <PageLoading />;
  const backupBytes = byteLength(backupPassword);
  const backupShort = backupBytes > 0 && backupBytes < recommendedBackupPassword;
  const backupValid = backupBytes >= minBackupPassword && backupBytes <= maxBackupPassword;

  return (
    <div className="flex flex-col gap-4">
      <p className="text-fg-muted m-0 text-sm">{label('scope')}</p>
      {status && <Alert type={pending ? 'warning' : 'info'} showIcon title={status} />}
      {pending ? (
        <div>
          <Button
            type="primary"
            onClick={() =>
              start({
                title: label('reboot'),
                okText: label('reboot'),
                run: async (password) => {
                  await call('reboot', { password });
                  setStatus(label('rebooting'));
                }
              })
            }
          >
            {label('reboot')}
          </Button>
        </div>
      ) : (
        <>
          <Panel>
            <PanelTitle className="mb-2">{label('export')}</PanelTitle>
            <p className="text-fg-muted mt-0 mb-3 text-sm">{label('encryption')}</p>
            <Checkbox
              className="mb-3"
              checked={encrypt}
              onChange={(e) => setEncrypt(e.target.checked)}
            >
              {label('encrypt')}
            </Checkbox>
            {encrypt ? (
              <>
                <label className="flex flex-col gap-2">
                  {label('backupPassword')}
                  <Input.Password
                    autoComplete="new-password"
                    value={backupPassword}
                    status={backupShort ? 'warning' : undefined}
                    onChange={(e) => setBackupPassword(e.target.value)}
                  />
                </label>
                {backupShort && (
                  <div className="text-warning mt-1 text-xs">{label('backupPasswordShort')}</div>
                )}
              </>
            ) : (
              <Alert type="warning" showIcon title={label('unencryptedWarning')} />
            )}
            <label className="mt-3 flex flex-col gap-2">
              {label('backupFilename')}
              <Input
                value={backupName ?? suggestedBackupName}
                placeholder={suggestedBackupName}
                maxLength={maxBackupNameLength}
                suffix=".nkos"
                onChange={(e) => setBackupName(e.target.value)}
              />
            </label>
            <Button
              className="mt-3"
              disabled={encrypt && !backupValid}
              onClick={() =>
                start({
                  title: label('export'),
                  okText: label('download'),
                  run: download
                })
              }
            >
              {label('download')}
            </Button>
          </Panel>

          <Panel>
            <PanelTitle className="mb-3">{label('restore')}</PanelTitle>
            {!available && <Alert className="mb-3" type="warning" title={label('updateBase')} />}
            <div className="flex flex-col gap-3">
              <div>
                <input
                  ref={fileInput}
                  className="hidden"
                  type="file"
                  accept=".nkos"
                  onChange={(e) => void selectArchive(e.currentTarget)}
                />
                <Button icon={<FileUpIcon size={16} />} onClick={() => fileInput.current?.click()}>
                  {label('chooseFile')}
                </Button>
                {file && <span className="text-fg-muted ml-3 text-sm break-all">{file.name}</span>}
              </div>
              {fileError && <Alert type="error" showIcon title={fileError} />}
              {plainFile ? (
                <Alert type="warning" showIcon title={label('plainArchive')} />
              ) : (
                <label className="flex flex-col gap-2">
                  {label('archivePassword')}
                  <Input.Password
                    autoComplete="off"
                    value={archivePassword}
                    onChange={(e) => setArchivePassword(e.target.value)}
                  />
                </label>
              )}
              <Radio.Group
                className="flex! flex-col gap-2"
                value={mode}
                onChange={(e) => setMode(e.target.value)}
              >
                <Radio value="migrate">
                  <div>{label('migrate')}</div>
                  <div className="text-fg-muted text-xs">{label('migrationHint')}</div>
                </Radio>
                <Radio value="device">
                  <div>{label('device')}</div>
                  <div className="text-fg-muted text-xs">{label('deviceHint')}</div>
                </Radio>
              </Radio.Group>
            </div>
            <Button
              className="mt-4"
              disabled={!available || !file || (!plainFile && !archivePassword)}
              onClick={() =>
                start({
                  title: label('restore'),
                  okText: label('preview'),
                  run: (password) => inspect('restore', password)
                })
              }
            >
              {label('preview')}
            </Button>
          </Panel>

          <Panel>
            <PanelTitle className="mb-3">{label('reset')}</PanelTitle>
            <div className="flex flex-col gap-3">
              <Checkbox checked={keepUsers} onChange={(e) => setKeepUsers(e.target.checked)}>
                {label('keepUsers')}
              </Checkbox>
              <Checkbox checked={keepApps} onChange={(e) => setKeepApps(e.target.checked)}>
                {label('keepApps')}
              </Checkbox>
              <p className="text-fg-muted m-0 text-sm">{label('resetHint')}</p>
              <p className="text-fg-muted m-0 text-sm">{label('resetHistory')}</p>
              {!keepUsers && <Alert type="warning" title={label('resetUsers')} />}
            </div>
            <Button
              className="mt-4"
              danger
              disabled={!available}
              onClick={() =>
                start({
                  title: label('reset'),
                  okText: label('preview'),
                  danger: true,
                  run: (password) => inspect('reset', password)
                })
              }
            >
              {label('preview')}
            </Button>
          </Panel>
        </>
      )}

      <Modal
        open={!!ask}
        title={shown.current?.title}
        onCancel={() => {
          if (!busy) closeAsk();
        }}
        closable={!busy}
        maskClosable={!busy}
        destroyOnHidden
        footer={[
          <Button key="cancel" disabled={busy} onClick={closeAsk}>
            {label('cancel')}
          </Button>,
          <Button
            key="ok"
            type="primary"
            danger={shown.current?.danger}
            loading={busy}
            disabled={!adminPassword}
            onClick={() => void confirmAsk()}
          >
            {shown.current?.okText}
          </Button>
        ]}
      >
        <div className="flex flex-col gap-3">
          {error && <Alert type="error" showIcon title={error} />}
          <label className="flex flex-col gap-2">
            {label('password')}
            <Input.Password
              autoFocus
              autoComplete="current-password"
              value={adminPassword}
              disabled={busy}
              onChange={(e) => setAdminPassword(e.target.value)}
              onPressEnter={() => void confirmAsk()}
            />
          </label>
        </div>
      </Modal>

      <Modal
        open={!!preview}
        title={label('preview')}
        onCancel={() => {
          if (!busy) setPreview(undefined);
        }}
        closable={!busy}
        maskClosable={!busy}
        footer={[
          <Button key="cancel" disabled={busy} onClick={() => setPreview(undefined)}>
            {label('cancel')}
          </Button>,
          <Button
            key="apply"
            danger
            type="primary"
            loading={busy}
            disabled={!checked}
            onClick={() => void apply()}
          >
            {label('apply')}
          </Button>
        ]}
      >
        {error && <Alert type="error" showIcon title={error} />}
        <Alert type="warning" showIcon title={label('disconnect')} />
        <div className="my-3 max-h-72 overflow-auto break-all">
          {preview?.data.version && (
            <p>
              {label('source')}: {preview.data.version}
            </p>
          )}
          <strong>{label('changed')}</strong>
          <ul>
            {preview?.data.changed.map((p) => (
              <li key={p}>{p}</li>
            ))}
          </ul>
          {!!preview?.data.skipped.length && (
            <>
              <strong>{label('skipped')}</strong>
              <ul>
                {preview.data.skipped.map((p) => (
                  <li key={p}>{p}</li>
                ))}
              </ul>
            </>
          )}
          {!!preview?.data.removePackages.length && (
            <>
              <strong>{label('removePackages')}</strong>
              <p>{preview.data.removePackages.join(', ')}</p>
            </>
          )}
          {!!preview?.data.packages.length && (
            <>
              <strong>{label('inventory')}</strong>
              <p>{preview.data.packages.join(', ')}</p>
            </>
          )}
        </div>
        <Checkbox checked={checked} disabled={busy} onChange={(e) => setChecked(e.target.checked)}>
          {label('confirm')}
        </Checkbox>
      </Modal>
    </div>
  );
};
