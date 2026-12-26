import { ChangeEvent, useEffect, useEffectEvent, useRef, useState } from 'react';
import { Button, Divider, Input, Tree } from 'antd';
import type { InputRef, PopoverProps, TreeDataNode } from 'antd';
import clsx from 'clsx';
import { useSetAtom } from 'jotai';
import { DownloadIcon, FileIcon, FolderIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import {
  cancelDownloadImage,
  checkImageUpload,
  downloadImage,
  downloadTorrent,
  imageEnabled,
  selectTorrentImages,
  statusImage
} from '@/api/download.ts';
import type { TorrentChoice, TorrentPeers } from '@/api/download.ts';
import { notifyAuthExpired } from '@/lib/auth-events.ts';
import { readTransferProgress, transferBytes } from '@/lib/download-progress';
import { pollWhileVisible } from '@/lib/visible-poll.ts';
import { keyboardLockAtom } from '@/jotai/keyboard.ts';
import { transferKey } from '@/hooks/useComputerTransfer.ts';
import { MenuItem } from '@/components/menu-item.tsx';

import './download-progress.css';

import { MenuTitle } from '@/components/ui/menu.tsx';

const imageUpdatedEvent = 'nanokvm:image-updated';
const isTorrentFile = (name: string) => /\.torrent$/i.test(name);
const isImage = (name: string) => /\.(iso|img)(\.(gz|xz|zst))?$/i.test(name);
const isImageOrTorrent = (name: string) => isImage(name) || isTorrentFile(name);
// The server takes a body of at most 8 MiB: 6 MiB become 8 MiB of base64, less room for the JSON around it.
const maxTorrentFile = (6 << 20) - (64 << 10);

// A torrent's images as a tree of its directories: a directory's key is "dir:" and its path, an image's key its
// index in the torrent.
function choiceTree(choices: TorrentChoice[]): TreeDataNode[] {
  const root: TreeDataNode[] = [];
  const dirs = new Map<string, TreeDataNode[]>();
  for (const c of choices) {
    const parts = c.path.split('/');
    let level = root;
    for (let i = 0; i < parts.length - 1; i++) {
      const key = `dir:${parts.slice(0, i + 1).join('/')}`;
      let children = dirs.get(key);
      if (!children) {
        children = [];
        dirs.set(key, children);
        level.push({
          key,
          title: (
            <span className="flex min-w-0 items-start gap-1.5">
              <FolderIcon size={14} className="text-warning shrink-0" />
              <span className="min-w-0 break-all" title={parts[i]}>
                {parts[i]}
              </span>
            </span>
          ),
          children
        });
      }
      level = children;
    }
    level.push({
      key: String(c.index),
      isLeaf: true,
      title: (
        <span className="flex min-w-0 items-start gap-1.5">
          <FileIcon size={14} className="text-fg-muted shrink-0" />
          <span className="min-w-0 flex-1 break-all" title={c.path}>
            {parts[parts.length - 1]}
          </span>
          <span className="text-fg-muted shrink-0 tabular-nums">{transferBytes(c.size)}</span>
        </span>
      )
    });
  }
  return root;
}

async function torrentBase64(file: File) {
  const bytes = new Uint8Array(await file.arrayBuffer());
  let binary = '';
  for (let i = 0; i < bytes.length; i += 0x8000) {
    binary += String.fromCharCode(...bytes.subarray(i, i + 0x8000));
  }
  return btoa(binary);
}

// label, className, placement: the button outside a toolbar (see MenuItem).
// inline: the form itself, in a page that gives it a title and a width.
export const DownloadImage = ({
  label = false,
  className,
  placement,
  inline = false
}: {
  label?: boolean;
  className?: string;
  placement?: PopoverProps['placement'];
  inline?: boolean;
} = {}) => {
  const { t } = useTranslation();
  const setKeyboardLock = useSetAtom(keyboardLockAtom);

  const [input, setInput] = useState('');
  const [sha256sum, setSha256sum] = useState('');
  const [status, setStatus] = useState('');
  const [log, setLog] = useState('');
  const [progress, setProgress] = useState(() => readTransferProgress());
  const [transferName, setTransferName] = useState('');
  const [isCancelling, setIsCancelling] = useState(false);
  const [isRemoteDownloading, setIsRemoteDownloading] = useState(false);
  const [diskEnabled, setDiskEnabled] = useState<boolean | null>(null);
  const [checkingFile, setCheckingFile] = useState(false);
  const [diskCheckFailed, setDiskCheckFailed] = useState(false);
  const [popoverKey, setPopoverKey] = useState(0);
  // A torrent's images while it waits for a choice, and the indices ticked.
  const [choices, setChoices] = useState<TorrentChoice[]>([]);
  const [picked, setPicked] = useState<number[]>([]);
  const [choosing, setChoosing] = useState(false);
  const [torrentPhaseLabel, setTorrentPhaseLabel] = useState<
    'download.torrentMetadata' | 'download.torrentVerifying'
  >();
  // Why the server refused a choice: kept apart from the log, which every status poll clears.
  const [choiceError, setChoiceError] = useState('');
  const [peers, setPeers] = useState<TorrentPeers | null>(null);
  const choicesKey = useRef('');

  const inputRef = useRef<InputRef>(null);
  const [selectedFile, setSelectedFile] = useState<File | null>(null);
  const [isDragging, setIsDragging] = useState(false);

  const stopPolling = useRef<(() => void) | undefined>(undefined);
  const pollingGeneration = useRef(0);
  const remoteDownloadActive = useRef(false);
  const fileUploadActive = useRef(false);
  const [localUpload, setLocalUpload] = useState<{
    id: string;
    controller: AbortController;
  } | null>(null);
  const downloadRequestGeneration = useRef(0);

  const startInitialPolling = useEffectEvent(() => startStatusPolling());

  useEffect(() => {
    checkDiskEnabled();
    startInitialPolling();
    window.addEventListener('nanokvm:usb-updated', checkDiskEnabled);
    return () => {
      window.removeEventListener('nanokvm:usb-updated', checkDiskEnabled);
      stopStatusPolling();
      downloadRequestGeneration.current += 1;
      setKeyboardLock({ source: 'download-popover', locked: false });
    };
  }, [setKeyboardLock]);

  function checkDiskEnabled() {
    imageEnabled()
      .then((res) => {
        if (res.code !== 0) throw new Error(res.msg);
        setDiskEnabled(res.data.enabled);
        setDiskCheckFailed(false);
      })
      .catch(() => {
        setDiskEnabled(null);
        setDiskCheckFailed(true);
      });
  }

  function handleOpenChange(open: boolean) {
    if (open) {
      checkDiskEnabled();
      startStatusPolling();
      setKeyboardLock({ source: 'download-popover', locked: true });
      setPopoverKey((prevKey) => prevKey + 1); // Force re-render
    } else {
      setKeyboardLock({ source: 'download-popover', locked: false });

      // The server can also report a file upload started in another tab.
      const transferActive =
        transferring || remoteDownloadActive.current || fileUploadActive.current;
      if (!transferActive) {
        setInput('');
        setSha256sum('');
        setStatus('');
        setLog('');
        setIsCancelling(false);
        setIsRemoteDownloading(false);
        stopStatusPolling();
      }
    }
  }

  function handleChange(e: ChangeEvent<HTMLInputElement>) {
    setInput(e.target.value);
  }

  function handleSha256Change(e: ChangeEvent<HTMLInputElement>) {
    setSha256sum(e.target.value);
  }

  function getValidatedSHA256() {
    const checksum = sha256sum.trim();
    if (checksum && !/^[a-fA-F0-9]{64}$/.test(checksum)) {
      setStatus('failed');
      setLog(t('download.invalidSHA256'));
      return null;
    }

    return checksum;
  }

  function startStatusPolling() {
    stopStatusPolling();
    const generation = pollingGeneration.current;
    getDownloadStatus(generation);
    stopPolling.current = pollWhileVisible(() => getDownloadStatus(generation), 1000);
  }

  function stopStatusPolling() {
    pollingGeneration.current += 1;
    stopPolling.current?.();
    stopPolling.current = undefined;
  }

  function finishImageTransfer(refreshImages: boolean) {
    stopStatusPolling();
    remoteDownloadActive.current = false;
    fileUploadActive.current = false;
    setIsRemoteDownloading(false);
    setStatus('success');
    setLog(t('download.success'));

    if (refreshImages) {
      window.dispatchEvent(new Event(imageUpdatedEvent));
    }
  }

  function getDownloadStatus(generation = pollingGeneration.current) {
    statusImage()
      .then((rsp) => {
        // Ignore a response from a previous polling session. This can happen when
        // a download is started while the initial status request is still pending.
        if (generation !== pollingGeneration.current) return;

        if (rsp.code !== 0) throw new Error('status unavailable');
        if (rsp.data.status === 'idle' && fileUploadActive.current) return;
        if (rsp.data.status) {
          setStatus(rsp.data.status);
          if (rsp.data.status === 'in_progress') {
            const isUrl = /^https?:\/\//.test(rsp.data.file);
            const isRemoteDownload = isUrl || rsp.data.torrent === true;
            remoteDownloadActive.current = isRemoteDownload;
            setIsRemoteDownloading(isRemoteDownload);
            setProgress(readTransferProgress(rsp.data));
            setTransferName(rsp.data.file || '');
            setLog('');
            if (isUrl) setInput(rsp.data.file);
          }
          showChoices(rsp.data.status === 'in_progress' ? (rsp.data.choices ?? []) : []);
          setTorrentPhaseLabel(
            rsp.data.status !== 'in_progress'
              ? undefined
              : rsp.data.metadata
                ? 'download.torrentMetadata'
                : rsp.data.verifying
                  ? 'download.torrentVerifying'
                  : undefined
          );
          setPeers(rsp.data.status === 'in_progress' ? (rsp.data.peers ?? null) : null);
          if (rsp.data.status === 'checksum_failed') {
            remoteDownloadActive.current = false;
            setIsRemoteDownloading(false);
            setLog(t('download.checksumFailed'));
            stopStatusPolling();
          }
          if (rsp.data.status === 'failed') {
            remoteDownloadActive.current = false;
            setIsRemoteDownloading(false);
            setLog(
              rsp.data.error ? `${t('download.failed')}: ${rsp.data.error}` : t('download.failed')
            );
            stopStatusPolling();
          }
          if (rsp.data.status === 'success') {
            const completedRemoteDownload = remoteDownloadActive.current;
            finishImageTransfer(completedRemoteDownload);
          }
          if (rsp.data.status === 'idle') {
            if (fileUploadActive.current) return;

            remoteDownloadActive.current = false;
            setIsRemoteDownloading(false);
            setLog('');
            stopStatusPolling();
          }
        }
      })
      .catch(() => {
        if (generation !== pollingGeneration.current) return;
        setLog(t('capture.downloadStatusFailed'));
      });
  }

  // The same images as before keep what is ticked.
  function showChoices(next: TorrentChoice[]) {
    const key = next.map((c) => c.index).join(',');
    if (key === choicesKey.current) return;
    choicesKey.current = key;
    setChoices(next);
    setPicked([]);
    setChoiceError('');
  }

  function chooseImages() {
    if (picked.length === 0 || choosing) return;
    setChoosing(true);
    selectTorrentImages(picked)
      .then((rsp) => {
        if (rsp.code !== 0) {
          setChoiceError(rsp.msg || t('download.failed'));
          return;
        }
        setChoiceError('');
        choicesKey.current = '';
        setChoices([]);
        setPicked([]);
      })
      .catch(() => setChoiceError(t('download.failed')))
      .finally(() => setChoosing(false));
  }

  function download(url?: string) {
    if (!url) return;
    const checksum = getValidatedSHA256();
    if (checksum === null) return;
    const trimmed = url.trim();
    if (trimmed.startsWith('magnet:')) {
      startRemote(() => downloadTorrent({ magnet: trimmed, sha256sum: checksum }), trimmed);
      return;
    }
    startRemote(() => downloadImage(url, checksum), url);
  }

  // A download the device makes itself (a URL or a torrent): its status is polled once the request has created it.
  function startRemote(request: () => Promise<{ code: number; msg: string }>, name: string) {
    // Invalidate the status request started when the popover was opened.
    // Start polling only after the download request has created the server-side
    // download state, otherwise the first response can still be `idle`.
    stopStatusPolling();
    const requestGeneration = ++downloadRequestGeneration.current;
    remoteDownloadActive.current = true;
    setIsRemoteDownloading(true);
    setStatus('in_progress');
    setLog('');
    setTorrentPhaseLabel(undefined);
    setProgress(readTransferProgress());
    setTransferName(name);

    request()
      .then((rsp) => {
        if (requestGeneration !== downloadRequestGeneration.current) return;

        if (rsp.code !== 0) {
          stopStatusPolling();
          remoteDownloadActive.current = false;
          setIsRemoteDownloading(false);
          setStatus('failed');
          setLog(rsp.msg || t('download.failed'));
          return;
        }

        startStatusPolling();
      })
      .catch(() => {
        if (requestGeneration !== downloadRequestGeneration.current) return;

        stopStatusPolling();
        remoteDownloadActive.current = false;
        setIsRemoteDownloading(false);
        setStatus('failed');
        setLog(t('download.failed'));
      });
  }

  function cancelDownload() {
    if (isCancelling) return;

    downloadRequestGeneration.current += 1;
    setIsCancelling(true);
    cancelDownloadImage()
      .then((rsp) => {
        if (rsp.code !== 0) {
          setLog(rsp.msg || t('download.cancelFailed'));
          if (remoteDownloadActive.current) {
            startStatusPolling();
          }
          return;
        }

        stopStatusPolling();
        remoteDownloadActive.current = false;
        setIsRemoteDownloading(false);
        setStatus('idle');
        setLog('');
      })
      .catch(() => {
        setLog(t('download.cancelFailed'));
      })
      .finally(() => {
        setIsCancelling(false);
      });
  }

  function cancelUpload() {
    // The server may not see the closed connection while it writes what it has.
    if (!localUpload) return;
    cancelDownloadImage(localUpload.id).catch(() => {});
    localUpload.controller.abort();
  }

  async function startTorrentFile(file: File) {
    if (file.size > maxTorrentFile) {
      setStatus('failed');
      setLog(t('download.torrentTooLarge'));
      return;
    }
    const checksum = getValidatedSHA256();
    if (checksum === null) return;
    let torrent: string;
    try {
      torrent = await torrentBase64(file);
    } catch {
      setStatus('failed');
      setLog(t('download.failed'));
      return;
    }
    setSelectedFile(null);
    startRemote(() => downloadTorrent({ torrent, sha256sum: checksum }), file.name);
  }

  async function checkAndUpload(file: File | null) {
    if (!file || checkingFile) return;
    if (isTorrentFile(file.name)) {
      await startTorrentFile(file);
      return;
    }
    const generation = downloadRequestGeneration.current;
    setCheckingFile(true);
    try {
      await checkImageUpload(file);
      if (generation === downloadRequestGeneration.current) upload(file);
    } catch (error) {
      if (generation !== downloadRequestGeneration.current) return;
      stopStatusPolling();
      setStatus('failed');
      setLog(error instanceof Error ? error.message : t('download.failed'));
    } finally {
      if (generation === downloadRequestGeneration.current) setCheckingFile(false);
    }
  }

  function handleFileChange(e: React.ChangeEvent<HTMLInputElement>) {
    const file = e.target.files?.[0] ?? null;
    if (!file || !isImageOrTorrent(file.name)) {
      setStatus('failed');
      setLog(t('download.imageOrTorrentRequired'));
      return;
    }
    setIsRemoteDownloading(false);
    remoteDownloadActive.current = false;
    setStatus('idle');
    setLog('');
    setSelectedFile(file);
    stopStatusPolling();
  }

  function upload(file: File | null) {
    if (!file || localUpload) return;

    if (!file || !isImage(file.name)) {
      setStatus('failed');
      setLog(t('download.imageFileRequired'));
      return;
    }

    const checksum = getValidatedSHA256();
    if (checksum === null) return;

    setStatus('in_progress');
    remoteDownloadActive.current = false;
    fileUploadActive.current = true;
    setIsRemoteDownloading(false);
    setLog('');
    setTorrentPhaseLabel(undefined);
    setProgress(readTransferProgress());
    setTransferName(file.name);

    const controller = new AbortController();
    const id = transferKey();
    setLocalUpload({ id, controller });
    const formData = new FormData();
    formData.append('file', file);

    fetch('/api/download/file', {
      method: 'POST',
      headers: {
        'X-SHA256-Sum': checksum,
        'X-Upload-ID': id
      },
      signal: controller.signal,
      body: formData
    })
      .then(async (response) => {
        // Error pages from the server or a proxy (e.g. 413) need not be JSON.
        const rsp = await response.json().catch(() => null);
        if (response.status === 401) {
          // Same as the shared HTTP client: the session expired, sign in again.
          notifyAuthExpired();
        }
        if (!response.ok || rsp?.code !== 0) {
          const message = rsp?.msg === 'sha256 mismatch' ? t('download.checksumFailed') : rsp?.msg;
          throw new Error(message || `${t('download.failed')} (HTTP ${response.status})`);
        }

        finishImageTransfer(true);
        setSelectedFile(null);
      })
      .catch((error: unknown) => {
        fileUploadActive.current = false;
        stopStatusPolling();
        if (controller.signal.aborted) {
          setStatus('idle');
          setLog('');
          window.dispatchEvent(new Event(imageUpdatedEvent));
          return;
        }
        setStatus('failed');
        setLog(error instanceof Error ? error.message : t('download.failed'));
      })
      .finally(() => {
        setLocalUpload(null);
      });

    startStatusPolling();
  }

  const transferring = status === 'in_progress';
  const percentLabel = progress.percent === null ? '—' : `${progress.percent.toFixed(1)}%`;
  const speedLabel = progress.speed === null ? null : `${transferBytes(progress.speed)}/s`;
  const labelDetail =
    label && transferring && choices.length === 0
      ? [
          torrentPhaseLabel ? t(torrentPhaseLabel) : speedLabel,
          progress.percent === null ? null : percentLabel
        ]
          .filter(Boolean)
          .join(' · ')
      : undefined;
  const progressStyle = progress.percent === null ? undefined : { width: `${progress.percent}%` };
  let filename = transferName;
  if (/^https?:\/\//.test(transferName)) {
    try {
      filename = decodeURIComponent(
        new URL(transferName).pathname.split('/').pop() || transferName
      );
    } catch {
      /* Keep the supplied filename. */
    }
  }

  const content = (
    <div
      key={popoverKey}
      className={clsx(
        'min-w-0',
        !inline &&
          (choices.length > 0
            ? 'w-[min(560px,calc(100vw-4.5rem))]'
            : 'w-[min(360px,calc(100vw-4.5rem))]')
      )}
    >
      {!inline && (
        <>
          <MenuTitle>{t('download.title')}</MenuTitle>
          <Divider style={{ margin: '10px 0 10px 0' }} />
        </>
      )}

      {diskEnabled !== true && (
        <div className="text-warning mb-2 flex flex-wrap items-center gap-2">
          <span>
            {t(
              diskCheckFailed
                ? 'capture.storageCheckFailed'
                : diskEnabled === false
                  ? 'capture.storageUnavailable'
                  : 'capture.checking'
            )}
          </span>
          <Button size="small" onClick={checkDiskEnabled}>
            {t('settings.usb.reload')}
          </Button>
        </div>
      )}
      {diskEnabled !== true && isRemoteDownloading && status === 'in_progress' && (
        <Button danger loading={isCancelling} onClick={cancelDownload}>
          {t('download.cancel')}
        </Button>
      )}
      {diskEnabled === true && (
        <fieldset disabled={checkingFile} className="m-0 min-w-0 space-y-2 border-0 p-0">
          <div>
            <div className="text-fg-muted mb-1">{t('download.input')}</div>
            <div className="flex items-center gap-1">
              <Input
                ref={inputRef}
                value={input}
                onChange={handleChange}
                disabled={status === 'in_progress'}
                placeholder={t('download.inputPlaceholder')}
                className="min-w-0 flex-1"
              />
              <Button
                type="primary"
                className="w-16 shrink-0 px-0"
                danger={isRemoteDownloading && status === 'in_progress'}
                onClick={() =>
                  isRemoteDownloading && status === 'in_progress'
                    ? cancelDownload()
                    : download(input)
                }
                disabled={isCancelling || (status === 'in_progress' && !isRemoteDownloading)}
              >
                {isRemoteDownloading && status === 'in_progress'
                  ? t('download.cancel')
                  : t('download.ok')}
              </Button>
            </div>
          </div>
          <div>
            <div className="text-fg-muted mb-1">{t('download.sha256')}</div>
            <Input
              value={sha256sum}
              onChange={handleSha256Change}
              disabled={status === 'in_progress'}
              maxLength={64}
              placeholder={t('download.sha256Placeholder')}
            />
          </div>
          <div>
            <div className="text-fg-muted mb-1">{t('download.inputfile')}</div>
            <div className="flex items-center gap-1">
              <div
                className={clsx(
                  'flex h-10 min-w-0 flex-1 flex-col items-center justify-center rounded-xl border-2 border-solid transition',
                  isDragging ? 'border-accent bg-neutral-500' : 'border-line',
                  status === 'in_progress'
                    ? 'cursor-not-allowed bg-neutral-700 opacity-50'
                    : 'hover:bg-tint/15 cursor-pointer'
                )}
                onDrop={(e) => {
                  if (checkingFile || status === 'in_progress') return; // deaktiviert
                  e.preventDefault();
                  setIsDragging(false);
                  const file = e.dataTransfer.files?.[0] ?? null;
                  if (!file || !isImageOrTorrent(file.name)) {
                    setStatus('failed');
                    setLog(t('download.imageOrTorrentRequired'));
                    return;
                  }
                  setStatus('idle');
                  setLog('');
                  setSelectedFile(file);
                }}
                onDragOver={(e) => {
                  if (checkingFile || status === 'in_progress') return; // deaktiviert
                  e.preventDefault();
                  setIsDragging(true); // Datei wird über den Bereich gezogen
                }}
                onDragLeave={(e) => {
                  if (checkingFile || status === 'in_progress') return; // deaktiviert
                  e.preventDefault();
                  setIsDragging(false); // Maus verlässt Bereich
                }}
                onClick={() => {
                  if (checkingFile || status === 'in_progress') return; // deaktiviert
                  document.getElementById('file-upload')?.click();
                }}
              >
                <span className="text-fg w-full truncate px-2 text-center text-sm">
                  {selectedFile ? selectedFile.name : t('download.uploadbox')}
                </span>

                <Input
                  id="file-upload"
                  type="file"
                  accept=".iso,.img,.gz,.xz,.zst,.torrent"
                  onChange={handleFileChange}
                  disabled={status === 'in_progress'}
                  className="hidden"
                />
              </div>
              <Button
                type="primary"
                className="h-10 w-16 shrink-0 border-2 px-0"
                loading={checkingFile}
                onClick={() => checkAndUpload(selectedFile)}
                disabled={status === 'in_progress' || !selectedFile}
              >
                {t('download.ok')}
              </Button>
            </div>
          </div>
        </fieldset>
      )}
      {transferring && (
        <div className="mt-4 space-y-2">
          <div className="text-fg flex items-center justify-between gap-4 text-sm">
            <span>
              {t(
                torrentPhaseLabel ??
                  (choices.length > 0
                    ? 'download.torrentWaiting'
                    : progress.percent !== null && progress.percent >= 100
                      ? 'download.finishing'
                      : isRemoteDownloading
                        ? 'download.downloading'
                        : 'download.uploading')
              )}
            </span>
            <span className="tabular-nums">{percentLabel}</span>
            {localUpload && (
              <Button danger size="small" onClick={cancelUpload}>
                {t('download.cancel')}
              </Button>
            )}
          </div>
          {choices.length === 0 && (
            <>
              <div
                role="progressbar"
                aria-label={t('download.progress')}
                aria-valuemin={0}
                aria-valuemax={100}
                aria-valuenow={progress.percent ?? undefined}
                className="h-2 overflow-hidden rounded-full bg-neutral-700"
              >
                <div
                  className={clsx(
                    'download-progress-fill',
                    progress.percent === null && 'download-indeterminate'
                  )}
                  style={progressStyle}
                />
              </div>
              <div className="text-fg-muted flex items-center justify-between gap-4 text-xs tabular-nums">
                <span>
                  {progress.bytes === null ? '—' : transferBytes(progress.bytes)}
                  {progress.total ? ` / ${transferBytes(progress.total)}` : ''}
                </span>
                <span>{speedLabel ?? '—'}</span>
              </div>
            </>
          )}
          {peers && choices.length === 0 && (
            <div className="text-fg-muted text-xs tabular-nums">
              {t('download.torrentPeers', { connected: peers.connected, sending: peers.sending })}
              {peers.seeds >= 0 && ` · ${t('download.torrentSeeds', { count: peers.seeds })}`}
            </div>
          )}
          {filename && (
            <div className="text-fg-muted truncate text-xs" title={filename}>
              {filename}
            </div>
          )}
          {choices.length > 0 && (
            <div className="space-y-2 pt-1">
              <div className="text-fg text-sm">{t('download.torrentChoose')}</div>
              <Tree
                checkable
                blockNode
                selectable={false}
                defaultExpandAll
                treeData={choiceTree(choices)}
                checkedKeys={picked.map(String)}
                onCheck={(checked) => {
                  const keys = Array.isArray(checked) ? checked : checked.checked;
                  setChoiceError('');
                  setPicked(
                    keys
                      .map(String)
                      .filter((k) => !k.startsWith('dir:'))
                      .map(Number)
                  );
                }}
                className="torrent-choices max-h-60 overflow-y-auto bg-transparent text-xs"
              />
              {choiceError && (
                <div role="alert" className="text-danger text-sm wrap-break-word">
                  {choiceError}
                </div>
              )}
              <Button
                type="primary"
                size="small"
                loading={choosing}
                disabled={picked.length === 0}
                onClick={chooseImages}
              >
                {t('download.ok')}
              </Button>
            </div>
          )}
        </div>
      )}
      {log && (
        <div
          role={
            status === 'failed' || status === 'checksum_failed' || transferring ? 'alert' : 'status'
          }
          className={clsx(
            'pt-2 text-sm wrap-break-word',
            !inline && 'max-w-[360px]',
            status === 'failed' || status === 'checksum_failed' || transferring
              ? 'text-danger'
              : 'text-fg'
          )}
        >
          {log}
        </div>
      )}
    </div>
  );

  if (inline) return content;

  return (
    <MenuItem
      title={t('download.title')}
      icon={
        <span
          className="download-toolbar-icon"
          style={label ? { width: 18, height: 18 } : undefined}
          aria-hidden="true"
        >
          <DownloadIcon size={18} />
          {transferring && (
            <>
              <DownloadIcon size={18} className="download-arrow-wave" />
              <span className="download-mini-track">
                <span
                  className={clsx(
                    'download-mini-fill block',
                    progress.percent === null && 'download-indeterminate'
                  )}
                  style={progressStyle}
                />
              </span>
            </>
          )}
        </span>
      }
      content={content}
      onOpenChange={handleOpenChange}
      label={label}
      labelDetail={labelDetail || undefined}
      className={className}
      placement={placement}
    />
  );
};
