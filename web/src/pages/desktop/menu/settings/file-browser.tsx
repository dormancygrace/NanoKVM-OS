import { useEffect, useRef, useState, type DragEvent } from 'react';
import { Alert, Button, Checkbox, Input, Modal, Progress } from 'antd';
import { DownloadIcon, FileIcon, FolderIcon, PencilIcon, Trash2Icon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import type { UserDiskEntry, UserDiskListing } from '@/api/storage.ts';
import { confirmAction } from '@/components/ui/confirm.ts';

import { formatBytes, useFileError } from './file-text.ts';
import {
  dropEntries,
  planFromDrop,
  planFromFiles,
  type UploadPlan
} from './usb/user-disk-upload.ts';

type Reply<T = unknown> = { code: number; msg: string; data: T };

// Where the files are: the user disk, the NanoKVM's /data or its memory card. Paths
// are relative to the source's root, "." for the root itself.
export type FileSource = {
  list(path: string, offset: number): Promise<Reply<FileListing>>;
  upload(
    path: string,
    file: File,
    signal: AbortSignal,
    progress: (percent: number) => void
  ): Promise<Reply>;
  mkdir(path: string, existsOk?: boolean): Promise<Reply>;
  remove(path: string): Promise<Reply>;
  rename?(path: string, name: string): Promise<Reply>;
  downloadUrl(path: string): string;
};

export type FileListing = UserDiskListing & { truncated?: boolean };

// Work with several files and whole folders, which the NanoKVM does as a job
// (file-job.tsx). What is taken in one folder is put into another one.
export type FileManager = {
  running: boolean;
  // Grows with each finished job: the list is read again.
  finished: number;
  taken?: number;
  take(operation: 'copy' | 'move', paths: string[]): void;
  drop(): void;
  put(folder: string): Promise<void>;
  remove(paths: string[]): Promise<boolean>;
};

const shared = 'settings.usb.userDisk.files.';
const pageSize = 200;

// texts: a key prefix whose keys replace the user disk's where they exist.
// load: list the root at once (nothing to wait for, unlike the user disk).
// root: the name of the root in the path bar.
export const FileBrowser = ({
  source,
  title,
  texts,
  host = false,
  load = false,
  root = '/',
  busy,
  onBusy,
  manage
}: {
  source: FileSource;
  title?: string;
  texts?: string;
  host?: boolean;
  load?: boolean;
  root?: string;
  busy: boolean;
  onBusy: (value: boolean) => void;
  manage?: FileManager;
}) => {
  const { t } = useTranslation();
  const [listing, setListing] = useState<FileListing>();
  const [folder, setFolder] = useState('.');
  const [newFolder, setNewFolder] = useState('');
  const [error, setError] = useState('');
  const [progress, setProgress] = useState<number>();
  const [uploadName, setUploadName] = useState('');
  const [count, setCount] = useState({ done: 0, total: 0 });
  const [summary, setSummary] = useState('');
  const [dragging, setDragging] = useState(false);
  const [selected, setSelected] = useState<string[]>([]);
  const [renaming, setRenaming] = useState({ from: '', to: '' });
  const running = useRef(false);
  const abort = useRef<AbortController | null>(null);
  const picker = useRef<HTMLInputElement>(null);
  const folderPicker = useRef<HTMLInputElement>(null);
  const text = (key: string, options: Record<string, unknown> = {}) =>
    t(texts ? [texts + key, shared + key] : shared + key, options);
  const errorText = useFileError(texts);
  const blocked = host || busy || !!manage?.running;
  const join = (name: string) => (folder === '.' ? name : folder + '/' + name);

  useEffect(() => () => abort.current?.abort(), []);
  useEffect(() => {
    if (load) void run(() => refresh('.'));
    // Once, on the first render.
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, []);
  useEffect(() => {
    // A previous list is stale once the computer can write to the disk.
    if (host) setListing(undefined);
  }, [host]);

  useEffect(() => {
    if (manage?.finished) void run(() => refresh(folder));
    // After each job, for the folder that is open then.
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [manage?.finished]);

  const failure = (reason: string) => setError(errorText(reason));

  async function refresh(path: string, offset = 0) {
    const rsp = await source.list(path, offset);
    if (rsp.code !== 0) {
      setListing(undefined);
      failure(rsp.msg);
      return;
    }
    setFolder(path);
    setListing(rsp.data);
    setSelected([]);
  }

  async function run(action: () => Promise<void>) {
    if (running.current || host || busy) return;
    running.current = true;
    onBusy(true);
    setError('');
    try {
      await action();
    } catch {
      if (!abort.current?.signal.aborted) failure('io');
    } finally {
      running.current = false;
      abort.current = null;
      onBusy(false);
      setProgress(undefined);
    }
  }

  // A name that exists or is invalid is skipped, so the same folder can be
  // uploaded again after a partial failure. Other errors stop.
  async function upload(plan: UploadPlan | ((signal: AbortSignal) => Promise<UploadPlan>)) {
    await run(async () => {
      const signal = (abort.current = new AbortController()).signal;
      setSummary('');
      setUploadName('');
      setCount({ done: 0, total: 0 });
      setProgress(0);
      // Traversing a dropped folder is part of the upload: block other
      // actions and allow cancellation before any files have been discovered.
      const resolved = typeof plan === 'function' ? await plan(signal) : plan;
      signal.throwIfAborted();
      if (!resolved.files.length && !resolved.dirs.length) return;
      const skipped: string[] = [];
      const under = (path: string) => skipped.some((dir) => path.startsWith(dir + '/'));
      const skip = (msg: string) => msg === 'exists' || msg === 'path';
      let done = 0;
      setCount({ done, total: resolved.files.length });
      try {
        for (const dir of resolved.dirs) {
          if (signal.aborted) break;
          if (under(dir)) continue;
          setUploadName(dir + '/');
          setProgress(0);
          const rsp = await source.mkdir(join(dir), true);
          if (rsp.code === 0) continue;
          if (!skip(rsp.msg)) return failure(rsp.msg);
          skipped.push(dir);
        }
        for (const { path, file } of resolved.files) {
          if (signal.aborted) break;
          if (under(path)) continue;
          setUploadName(path);
          setProgress(0);
          const rsp = await source.upload(join(path), file, signal, setProgress);
          if (rsp.code === 0) setCount({ done: ++done, total: resolved.files.length });
          else if (skip(rsp.msg)) skipped.push(path);
          else return failure(rsp.msg);
        }
      } finally {
        if (resolved.files.length > 1 || skipped.length) {
          const names = skipped.slice(0, 10).join(', ') + (skipped.length > 10 ? ', …' : '');
          setSummary(
            text('uploaded', { done, total: resolved.files.length }) +
              (skipped.length ? ' ' + text('skipped', { names }) : '')
          );
        }
        if (!signal.aborted) await refresh(folder);
      }
    });
  }

  // Keep the browser from opening a dropped file in place of this page, even
  // while uploads are not possible.
  const dropProps = {
    onDragOver: (event: DragEvent) => {
      if (!event.dataTransfer.types.includes('Files')) return;
      event.preventDefault();
      const ok = !blocked && !!listing;
      event.dataTransfer.dropEffect = ok ? 'copy' : 'none';
      setDragging(ok);
    },
    onDragLeave: (event: DragEvent) => {
      if (!event.currentTarget.contains(event.relatedTarget as Node | null)) setDragging(false);
    },
    onDrop: (event: DragEvent) => {
      if (!event.dataTransfer.types.includes('Files')) return;
      event.preventDefault();
      setDragging(false);
      if (blocked || !listing || running.current) return;
      const dropped = dropEntries(event.dataTransfer);
      void upload((signal) => planFromDrop(dropped, signal));
    }
  };

  async function rename() {
    const { from, to } = renaming;
    setRenaming({ from: '', to: '' });
    if (!to || to === from) return;
    await run(async () => {
      const rsp = await source.rename!(join(from), to);
      if (rsp.code !== 0) failure(rsp.msg);
      await refresh(folder);
    });
  }

  // With a manager: whole folders too, as a job.
  async function removeSelected(manager: FileManager, names: string[]) {
    const ok = await confirmAction({
      title: text('deleteTitle'),
      content: text('manage.deleteConfirm', {
        names: names.slice(0, 10).join(', ') + (names.length > 10 ? ', …' : '')
      }),
      danger: true
    });
    if (ok) await manager.remove(names.map(join));
  }

  async function remove(entry: UserDiskEntry) {
    if (manage) return removeSelected(manage, [entry.name]);
    const ok = await confirmAction({
      title: text('deleteTitle'),
      content: text('deleteConfirm', { name: entry.name }),
      danger: true
    });
    if (!ok) return;
    await run(async () => {
      const rsp = await source.remove(join(entry.name));
      if (rsp.code !== 0) failure(rsp.msg);
      await refresh(folder);
    });
  }

  return (
    <section
      className={
        'text-fg border-line flex min-w-0 flex-col gap-3 rounded-sm border-t pt-4' +
        (dragging ? ' outline-accent outline-2 outline-offset-4 outline-dashed' : '')
      }
      {...dropProps}
    >
      <div className="font-medium">{title ?? text('title')}</div>
      {host ? (
        <Alert type="info" showIcon title={text('host')} />
      ) : (
        <>
          <p className="text-fg-muted m-0 text-xs">{text('hint')}</p>
          <div className="flex flex-wrap gap-2">
            <Button
              disabled={blocked}
              loading={busy && progress === undefined}
              onClick={() => void run(() => refresh(folder))}
            >
              {text(listing ? 'refresh' : 'browse')}
            </Button>
            {folder !== '.' && (
              <Button
                disabled={blocked}
                onClick={() =>
                  void run(() => refresh(folder.split('/').slice(0, -1).join('/') || '.'))
                }
              >
                {text('up')}
              </Button>
            )}
            <Button disabled={blocked || !listing} onClick={() => picker.current?.click()}>
              {text('upload')}
            </Button>
            <input
              ref={picker}
              type="file"
              multiple
              className="hidden"
              aria-label={text('upload')}
              onChange={(event) => {
                const files = Array.from(event.target.files ?? []);
                event.target.value = '';
                if (files.length) void upload(planFromFiles(files));
              }}
            />
            <Button disabled={blocked || !listing} onClick={() => folderPicker.current?.click()}>
              {text('uploadFolder')}
            </Button>
            <input
              ref={folderPicker}
              type="file"
              multiple
              {...{ webkitdirectory: '' }}
              className="hidden"
              aria-label={text('uploadFolder')}
              onChange={(event) => {
                const files = Array.from(event.target.files ?? []);
                event.target.value = '';
                if (files.length) void upload(planFromFiles(files));
              }}
            />
          </div>
          {listing && <p className="text-fg-muted m-0 text-xs">{text('dropHint')}</p>}
          {progress !== undefined && (
            <div className="space-y-2">
              {count.total > 1 && (
                <div className="text-fg-muted text-xs">
                  {text('progress', { done: count.done, total: count.total })}
                </div>
              )}
              <div className="text-sm break-all">{uploadName}</div>
              <Progress percent={progress} status="active" />
              <div className="text-fg-muted text-xs">{text('transferring')}</div>
              <Button onClick={() => abort.current?.abort()}>{text('cancel')}</Button>
            </div>
          )}
          {listing && (
            <>
              <nav className="flex flex-wrap items-center gap-1 text-sm break-all">
                {['', ...(folder === '.' ? [] : folder.split('/'))].map((part, i, parts) => {
                  const target = parts.slice(1, i + 1).join('/') || '.';
                  return (
                    <span key={i} className="flex items-center gap-1">
                      {i > 1 && <span className="text-fg-muted">/</span>}
                      {i === parts.length - 1 ? (
                        <span>{part || root}</span>
                      ) : (
                        <button
                          className="nanokvm-button-base cursor-pointer underline underline-offset-4 disabled:cursor-default disabled:opacity-50"
                          disabled={blocked}
                          onClick={() => void run(() => refresh(target))}
                        >
                          {part || root}
                        </button>
                      )}
                    </span>
                  );
                })}
              </nav>
              <div className="text-fg-muted text-xs">
                {text('space', {
                  free: formatBytes(listing.free),
                  total: formatBytes(listing.total)
                })}
              </div>
              <div className="flex flex-wrap gap-2">
                <Input
                  className="min-w-0 flex-1"
                  value={newFolder}
                  disabled={blocked}
                  placeholder={text('folderName')}
                  aria-label={text('folderName')}
                  onChange={(event) => setNewFolder(event.target.value)}
                />
                <Button
                  disabled={blocked || !newFolder || /[/\\]/.test(newFolder)}
                  onClick={() =>
                    void run(async () => {
                      const rsp = await source.mkdir(join(newFolder));
                      if (rsp.code !== 0) failure(rsp.msg);
                      else setNewFolder('');
                      await refresh(folder);
                    })
                  }
                >
                  {text('mkdir')}
                </Button>
              </div>
              {manage && !!listing.entries.length && (
                <div className="flex flex-wrap items-center gap-2">
                  <Checkbox
                    disabled={blocked}
                    checked={selected.length === listing.entries.length}
                    indeterminate={!!selected.length && selected.length < listing.entries.length}
                    onChange={(event) =>
                      setSelected(
                        event.target.checked ? listing.entries.map(({ name }) => name) : []
                      )
                    }
                  >
                    {selected.length
                      ? text('manage.selected', { value: selected.length })
                      : text('manage.selectAll')}
                  </Checkbox>
                  {!!selected.length && (
                    <>
                      {(['move', 'copy'] as const).map((operation) => (
                        <Button
                          key={operation}
                          disabled={blocked}
                          onClick={() => {
                            manage.take(operation, selected.map(join));
                            setSelected([]);
                          }}
                        >
                          {text('manage.' + operation)}
                        </Button>
                      ))}
                      <Button
                        danger
                        disabled={blocked}
                        onClick={() => void removeSelected(manage, selected)}
                      >
                        {text('delete')}
                      </Button>
                    </>
                  )}
                </div>
              )}
              {!!manage?.taken && (
                <div className="border-line flex flex-col gap-2 rounded-sm border p-3">
                  <div>{text('manage.taken', { value: manage.taken })}</div>
                  <div className="flex flex-wrap gap-2">
                    <Button
                      type="primary"
                      disabled={blocked}
                      onClick={() => void manage.put(folder)}
                    >
                      {text('manage.put')}
                    </Button>
                    <Button onClick={manage.drop}>{text('cancel')}</Button>
                  </div>
                </div>
              )}
              <ul className="m-0 max-h-80 list-none overflow-y-auto p-0">
                {listing.entries.map((entry) => (
                  <li
                    key={entry.name}
                    className="border-line flex min-w-0 flex-wrap items-center gap-2 border-b py-2"
                  >
                    {manage && (
                      <Checkbox
                        disabled={blocked}
                        checked={selected.includes(entry.name)}
                        aria-label={entry.name}
                        onChange={(event) =>
                          setSelected(
                            event.target.checked
                              ? [...selected, entry.name]
                              : selected.filter((name) => name !== entry.name)
                          )
                        }
                      />
                    )}
                    {entry.directory ? <FolderIcon size={18} /> : <FileIcon size={18} />}
                    <div className="min-w-0 flex-1 basis-1/2">
                      {entry.directory ? (
                        <button
                          className="nanokvm-button-base max-w-full cursor-pointer text-left break-all underline underline-offset-4 disabled:cursor-default disabled:opacity-50"
                          disabled={blocked}
                          onClick={() => void run(() => refresh(join(entry.name)))}
                        >
                          {entry.name}
                        </button>
                      ) : (
                        <span className="break-all">{entry.name}</span>
                      )}
                      <div className="text-fg-muted text-xs">
                        {!entry.directory && formatBytes(entry.size) + ' · '}
                        {new Date(entry.modifiedAt).toLocaleString()}
                      </div>
                    </div>
                    {!entry.directory && (
                      <Button
                        type="text"
                        disabled={blocked}
                        icon={<DownloadIcon size={16} />}
                        aria-label={text('download') + ': ' + entry.name}
                        href={blocked ? undefined : source.downloadUrl(join(entry.name))}
                        target="_blank"
                        rel="noopener noreferrer"
                      />
                    )}
                    {source.rename && (
                      <Button
                        type="text"
                        disabled={blocked}
                        icon={<PencilIcon size={16} />}
                        aria-label={text('manage.rename') + ': ' + entry.name}
                        onClick={() => setRenaming({ from: entry.name, to: entry.name })}
                      />
                    )}
                    <Button
                      type="text"
                      danger
                      disabled={blocked}
                      icon={<Trash2Icon size={16} />}
                      aria-label={text('delete') + ': ' + entry.name}
                      onClick={() => void remove(entry)}
                    />
                  </li>
                ))}
                {!listing.entries.length && <li className="text-fg-muted py-3">{text('empty')}</li>}
              </ul>
              {listing.truncated && (
                <p className="text-fg-muted m-0 text-xs">{text('truncated')}</p>
              )}
              {(listing.offset > 0 || listing.next) && (
                <div className="flex gap-2">
                  {listing.offset > 0 && (
                    <Button
                      disabled={blocked}
                      onClick={() =>
                        void run(() => refresh(folder, Math.max(0, listing.offset - pageSize)))
                      }
                    >
                      {text('previous')}
                    </Button>
                  )}
                  {listing.next && (
                    <Button
                      disabled={blocked}
                      onClick={() => void run(() => refresh(folder, listing.offset + pageSize))}
                    >
                      {text('next')}
                    </Button>
                  )}
                </div>
              )}
            </>
          )}
        </>
      )}
      {summary && (
        <Alert type="info" showIcon closable title={summary} onClose={() => setSummary('')} />
      )}
      {error && <Alert type="error" showIcon title={error} />}
      <Modal
        open={!!renaming.from}
        title={text('manage.rename')}
        okButtonProps={{ disabled: !renaming.to || /[/\\]/.test(renaming.to) }}
        onOk={() => void rename()}
        onCancel={() => setRenaming({ from: '', to: '' })}
        destroyOnHidden
      >
        <Input
          autoFocus
          value={renaming.to}
          aria-label={text('manage.rename')}
          onChange={(event) => setRenaming({ ...renaming, to: event.target.value })}
          onPressEnter={() => !/[/\\]/.test(renaming.to) && void rename()}
        />
      </Modal>
    </section>
  );
};
