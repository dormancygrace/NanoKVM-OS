import { useEffect, useRef, useState } from 'react';
import { Alert, Button, Input } from 'antd';
import { useTranslation } from 'react-i18next';

import * as api from '@/api/storage.ts';
import { requestErrorText } from '@/lib/request-error.ts';
import { getBaseUrl } from '@/lib/service.ts';
import { pollWhileVisible } from '@/lib/visible-poll.ts';

import { trackBrowserImage } from './browser-sessions.ts';

type Props = {
  drive: number;
  available: boolean;
  isOpen: boolean;
  source: 'browser' | 'url';
  onConnected: (value: boolean) => void;
};
type Status = api.RemoteMediaStatus;

export const RemoteImage = ({ drive, isOpen, source, onConnected, available }: Props) => {
  const { t } = useTranslation();
  const [file, setFile] = useState<File | null>(null);
  const [status, setStatus] = useState<Status>({ connected: false });
  const [connecting, setConnecting] = useState(false);
  const [error, setError] = useState('');
  const [url, setUrl] = useState('');
  const [username, setUsername] = useState('');
  const [password, setPassword] = useState('');
  const [domain, setDomain] = useState('');
  const isSMB = /^smb:\/\//i.test(url.trim());
  const socket = useRef<WebSocket | null>(null);
  const alive = useRef(true);
  const callback = useRef(onConnected);
  callback.current = onConnected;

  useEffect(() => {
    alive.current = true;
    return () => {
      alive.current = false;
      socket.current?.close();
    };
  }, []);
  useEffect(() => {
    if (!isOpen && !status.connected && !connecting) return;
    let disposed = false;
    const refresh = () =>
      api
        .getRemoteMedia(drive)
        .then((rsp) => {
          if (disposed || rsp.code !== 0) return;
          setStatus(rsp.data);
          callback.current(!!rsp.data.connected);
        })
        .catch(() => {});
    refresh();
    const stopPolling = pollWhileVisible(refresh, 2000);
    return () => {
      disposed = true;
      stopPolling();
    };
  }, [drive, isOpen, status.connected, connecting]);
  useEffect(() => {
    if (!connecting && !status.connected) return;
    const warn = (e: BeforeUnloadEvent) => {
      if (socket.current) {
        e.preventDefault();
        e.returnValue = '';
      }
    };
    window.addEventListener('beforeunload', warn);
    return () => window.removeEventListener('beforeunload', warn);
  }, [connecting, status.connected]);

  async function connect() {
    if (!file || socket.current || connecting || !available) return;
    setError('');
    setConnecting(true);
    const selected = file;
    try {
      await api.requireImageDrive(drive, { remote: true, connect: true });
    } catch (error) {
      if (alive.current) {
        setError(requestErrorText(error, t('image.remote.connectFailed')) || '');
        setConnecting(false);
      }
      return;
    }
    if (!alive.current) return;
    const ws = new WebSocket(`${getBaseUrl('ws')}/api/storage/remote/connect?drive=${drive}`);
    socket.current = ws;
    trackBrowserImage(ws);
    let pending = false;
    let receivedError = false;
    let mounted = false;
    ws.onopen = () =>
      ws.send(JSON.stringify({ type: 'open', name: selected.name, size: selected.size }));
    ws.onmessage = async (event) => {
      try {
        const data = JSON.parse(event.data);
        if (data.type === 'error') {
          receivedError = true;
          setError(data.message);
          ws.close();
        } else if (data.type === 'mounted') {
          mounted = true;
          setConnecting(false);
          setStatus({
            connected: true,
            source: 'browser',
            mounted: true,
            name: selected.name,
            readBytes: 0
          });
          callback.current(true);
          window.dispatchEvent(new Event('nanokvm:image-updated'));
        } else if (data.type === 'read') {
          const { id, offset, length } = data;
          if (
            pending ||
            !Number.isInteger(id) ||
            id < 0 ||
            id > 0xffffffff ||
            !Number.isSafeInteger(offset) ||
            offset < 0 ||
            !Number.isInteger(length) ||
            length < 1 ||
            length > 1048576 ||
            offset > selected.size ||
            length > selected.size - offset
          ) {
            throw new Error(t('image.remote.readFailed'));
          }
          pending = true;
          const block = await selected.slice(offset, offset + length).arrayBuffer();
          if (block.byteLength !== length) throw new Error(t('image.remote.readFailed'));
          const reply = new Uint8Array(4 + length);
          new DataView(reply.buffer).setUint32(0, id, false);
          reply.set(new Uint8Array(block), 4);
          if (ws.readyState === WebSocket.OPEN) ws.send(reply);
          pending = false;
        }
      } catch {
        receivedError = true;
        setError(t('image.remote.readFailed'));
        ws.close();
      }
    };
    ws.onclose = () => {
      if (socket.current !== ws) return;
      socket.current = null;
      setConnecting(false);
      if (!receivedError && !mounted) setError(t('image.remote.connectFailed'));
      window.dispatchEvent(new Event('nanokvm:image-updated'));
    };
  }

  async function connectURL() {
    if (!available) return;
    setError('');
    setConnecting(true);
    try {
      const options = { url: url.trim(), username, password };
      const rsp = isSMB
        ? await api.connectSMBImage({ ...options, domain }, drive)
        : await api.connectHTTPImage(options, drive);
      if (rsp.code !== 0) throw rsp;
      setStatus({ connected: true, source: isSMB ? 'smb' : 'http', mounted: false });
      callback.current(true);
      window.dispatchEvent(new Event('nanokvm:image-updated'));
    } catch (error) {
      const message = requestErrorText(error, t('image.remote.connectFailed'));
      if (message) setError(message);
    } finally {
      setPassword('');
      setConnecting(false);
    }
  }

  async function disconnect() {
    setError('');
    try {
      const rsp = await api.disconnectRemoteMedia(drive);
      if (rsp.code !== 0) throw rsp;
      socket.current?.close();
    } catch (error) {
      const message = requestErrorText(error, t('image.remote.disconnectFailed'));
      if (message) setError(message);
    }
  }

  return (
    <div className="flex flex-col gap-4">
      <p className="text-fg-muted text-sm">
        {t(
          (status.connected ? status.source : source) === 'browser'
            ? 'image.remote.hint'
            : 'image.remote.urlHint'
        )}
      </p>
      {!status.connected && !connecting && source === 'browser' && (
        <label className="border-line focus-within:outline-accent hover:bg-tint/15 flex h-10 cursor-pointer items-center justify-center rounded-xl border-2 border-solid transition focus-within:outline-2">
          <span className="text-fg w-full truncate px-2 text-center text-sm">
            {file ? file.name : t('image.remote.select')}
          </span>
          <input
            type="file"
            accept=".iso"
            className="sr-only"
            aria-label={t('image.remote.select')}
            onChange={(e) => {
              setFile(e.target.files?.[0] ?? null);
              setError('');
            }}
          />
        </label>
      )}
      {!status.connected && source === 'url' && (
        <div className="flex flex-col gap-3">
          <label className="flex flex-col gap-1">
            <span>{t('image.remote.urlAddress')}</span>
            <Input
              type="url"
              autoComplete="off"
              spellCheck={false}
              placeholder="https://server/image.iso"
              value={url}
              disabled={connecting}
              onChange={(e) => {
                setUrl(e.target.value);
                setError('');
              }}
            />
          </label>
          <span className="text-fg-muted text-sm">
            {t(isSMB ? 'image.remote.smbCredentialsHint' : 'image.remote.credentialsHint')}
          </span>
          <label className="flex flex-col gap-1">
            <span>{t('image.remote.username')}</span>
            <Input
              autoComplete="off"
              value={username}
              disabled={connecting}
              onChange={(e) => setUsername(e.target.value)}
            />
          </label>
          {isSMB && (
            <label className="flex flex-col gap-1">
              <span>{t('image.remote.domain')}</span>
              <Input
                autoComplete="off"
                value={domain}
                disabled={connecting}
                onChange={(e) => setDomain(e.target.value)}
              />
            </label>
          )}
          <label className="flex flex-col gap-1">
            <span>{t('image.remote.password')}</span>
            <Input.Password
              autoComplete="new-password"
              value={password}
              disabled={connecting}
              onChange={(e) => setPassword(e.target.value)}
            />
          </label>
        </div>
      )}
      {(error || status.error) && <Alert type="error" showIcon message={error || status.error} />}
      {status.connected && (
        <div className="flex flex-col gap-1">
          <span className="text-fg-muted text-sm">
            {t(status.source === 'browser' ? 'image.remote.browser' : 'image.remote.url')}
          </span>
          <span className="break-all">{status.name}</span>
          <span className="text-fg-muted text-sm">
            {t(status.mounted ? 'image.remote.mounted' : 'image.remote.connecting')}
            {status.mounted &&
              ` · ${(status.readBytes ?? 0) < 1048576 ? `${Math.ceil((status.readBytes ?? 0) / 1024)} KiB` : `${((status.readBytes ?? 0) / 1048576).toFixed(1)} MiB`} ${t('image.remote.read')}`}
          </span>
        </div>
      )}
      {status.connected ? (
        <Button onClick={disconnect}>{t('image.remote.disconnect')}</Button>
      ) : (
        <Button
          type="primary"
          loading={connecting}
          disabled={
            !available ||
            (source === 'url'
              ? !/^(https?|smb):\/\//i.test(url.trim()) || (isSMB && !username)
              : !file)
          }
          onClick={source === 'url' ? connectURL : connect}
        >
          {t(connecting ? 'image.remote.connecting' : 'image.remote.connect')}
        </Button>
      )}
    </div>
  );
};
