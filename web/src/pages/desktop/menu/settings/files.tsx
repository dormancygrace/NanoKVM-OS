import { useState } from 'react';

import * as files from '@/api/files.ts';

import { FileBrowser, type FileSource } from './file-browser.tsx';

const dataSource: FileSource = {
  list: files.listFiles,
  upload: files.uploadFile,
  mkdir: files.makeDirectory,
  remove: files.deleteFile,
  downloadUrl: files.fileDownloadUrl
};

// The files of /data, where the images and downloads are
// (server-cpp/src/storage/data_files.cpp). Opened from the sidebar.
export const Files = () => {
  const [busy, setBusy] = useState(false);
  return (
    <FileBrowser
      source={dataSource}
      texts="settings.files."
      root="/data"
      load
      busy={busy}
      onBusy={setBusy}
    />
  );
};
