import { useEffect, useMemo, useState } from 'react';
import { Segmented } from 'antd';
import { useTranslation } from 'react-i18next';

import * as files from '@/api/files.ts';
import { useFileJob } from '@/hooks/useFileJob.ts';

import { FileBrowser, type FileSource } from './file-browser.tsx';
import { FileJobPanel } from './file-job.tsx';
import { MemoryCardPanel } from './memory-card.tsx';

const sourceOf = (volume: files.Volume): FileSource => ({
  list: (path, offset) => files.listFiles(volume, path, offset),
  upload: (...args) => files.uploadFile(volume, ...args),
  mkdir: (path, existsOk) => files.makeDirectory(volume, path, existsOk),
  remove: (path) => files.deleteFile(volume, path),
  rename: (path, name) => files.renameFile(volume, path, name),
  downloadUrl: (path) => files.fileDownloadUrl(volume, path)
});

// What was marked to be copied or moved, until it is put into a folder.
type Taken = { operation: 'copy' | 'move'; volume: files.Volume; paths: string[] };

// The files of /data, where the images and downloads are, and of the memory
// card of a NanoKVM Pro (server-cpp/src/storage/data_files.cpp). Opened from
// the sidebar.
export const Files = () => {
  const { t } = useTranslation();
  const [busy, setBusy] = useState(false);
  const [hasSlot, setHasSlot] = useState(false);
  const [volume, setVolume] = useState<files.Volume>('data');
  // Whether the card can be read, and a number that grows with each change
  // of what is in the slot: the list starts anew.
  const [card, setCard] = useState({ readable: false, change: 0 });
  const [taken, setTaken] = useState<Taken>();
  const job = useFileJob();
  const source = useMemo(() => sourceOf(volume), [volume]);

  useEffect(() => {
    void files
      .filesAvailable()
      .then((rsp) => setHasSlot(rsp.code === 0 && rsp.data.card))
      .catch(() => undefined);
  }, []);

  return (
    <div className="flex flex-col gap-4">
      {hasSlot && (
        <Segmented
          block
          disabled={busy}
          value={volume}
          options={[
            { label: '/data', value: 'data' },
            { label: t('settings.files.card.title'), value: 'card' }
          ]}
          onChange={setVolume}
        />
      )}
      {volume === 'card' && (
        <MemoryCardPanel
          disabled={busy || job.running}
          onChange={(readable) => setCard(({ change }) => ({ readable, change: change + 1 }))}
        />
      )}
      <FileJobPanel job={job} />
      {(volume === 'data' || card.readable) && (
        <FileBrowser
          key={volume === 'data' ? 'data' : card.change}
          source={source}
          title={t('settings.files.menu')}
          texts="settings.files."
          root={volume === 'data' ? '/data' : t('settings.files.card.title')}
          load
          busy={busy}
          onBusy={setBusy}
          manage={{
            running: job.running,
            finished: job.finished,
            taken: taken?.paths.length,
            take: (operation, paths) => setTaken({ operation, volume, paths }),
            drop: () => setTaken(undefined),
            put: async (folder) => {
              if (!taken) return;
              if (await job.start({ ...taken, folderVolume: volume, folder })) setTaken(undefined);
            },
            remove: (paths) => job.start({ operation: 'delete', volume, paths })
          }}
        />
      )}
    </div>
  );
};
