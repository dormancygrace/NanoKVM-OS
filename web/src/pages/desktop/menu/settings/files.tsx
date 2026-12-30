import { useEffect, useMemo, useState } from 'react';
import { Segmented } from 'antd';
import { useTranslation } from 'react-i18next';

import * as files from '@/api/files.ts';
import { useFileJob } from '@/hooks/useFileJob.ts';

import { FileBrowser, type FileSource } from './file-browser.tsx';
import { FileJobPanel } from './file-job.tsx';
import { MemoryCardPanel } from './memory-card.tsx';

const sourceOf = (place: files.Place): FileSource => ({
  list: (path, offset) => files.listFiles(place, path, offset),
  upload: (...args) => files.uploadFile(place, ...args),
  mkdir: (path, existsOk) => files.makeDirectory(place, path, existsOk),
  remove: (path) => files.deleteFile(place, path),
  rename: (path, name) => files.renameFile(place, path, name),
  downloadUrl: (path) => files.fileDownloadUrl(place, path)
});

// What was marked to be copied or moved, until it is put into a folder.
type Taken = { operation: 'copy' | 'move'; place: files.Place; paths: string[] };

// The files of /data, where the images and downloads are, and of the memory
// card of a NanoKVM Pro (server-cpp/src/storage/data_files.cpp). Opened from
// the sidebar.
export const Files = () => {
  const { t } = useTranslation();
  const [busy, setBusy] = useState(false);
  const [hasSlot, setHasSlot] = useState(false);
  const [volume, setVolume] = useState<files.Volume>('data');
  // Whether the card can be read, which one it is, and a number that grows
  // with each change of what is in the slot: the list starts anew.
  const [card, setCard] = useState<{ readable: boolean; sequence?: string; change: number }>({
    readable: false,
    change: 0
  });
  const [taken, setTaken] = useState<Taken>();
  const job = useFileJob();
  const place = useMemo<files.Place>(
    () => (volume === 'card' ? { volume, sequence: card.sequence } : { volume }),
    [volume, card.sequence]
  );
  const source = useMemo(() => sourceOf(place), [place]);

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
          onChange={(readable, sequence) => {
            setCard(({ change }) => ({ readable, sequence, change: change + 1 }));
            // What was marked on another card is not on this one.
            setTaken((now) =>
              now?.place.volume === 'card' && now.place.sequence !== sequence ? undefined : now
            );
          }}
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
            take: (operation, paths) => setTaken({ operation, place, paths }),
            drop: () => setTaken(undefined),
            put: async (folder) => {
              if (!taken) return;
              const { operation, paths } = taken;
              const started = await job.start({
                operation,
                paths,
                volume: taken.place.volume,
                folderVolume: volume,
                folder,
                sequence: taken.place.sequence ?? place.sequence
              });
              if (started) setTaken(undefined);
            },
            remove: (paths) => job.start({ operation: 'delete', ...place, paths })
          }}
        />
      )}
    </div>
  );
};
