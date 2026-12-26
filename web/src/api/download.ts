import { http } from '@/lib/http.ts';

// Download image
export function downloadImage(file?: string, sha256sum?: string) {
  const data = {
    file: file ?? '',
    sha256sum: sha256sum ?? ''
  };
  return http.post('/api/download/image', data);
}

// An image by BitTorrent: a magnet link, or a .torrent file's bytes in base64. Its status and cancel are the
// image download's. A SHA-256 checks the one image chosen.
export function downloadTorrent(source: { magnet?: string; torrent?: string; sha256sum?: string }) {
  return http.post('/api/download/torrent', {
    magnet: source.magnet ?? '',
    torrent: source.torrent ?? '',
    sha256sum: source.sha256sum ?? ''
  });
}

// The images to download of a torrent that offers several, by the indices of the status's choices.
export function selectTorrentImages(files: number[]) {
  return http.post('/api/download/torrent/select', { files });
}

export async function checkImageUpload(file: File) {
  const result = await http.get('/api/download/file/check', { name: file.name, size: file.size });
  if (result.code !== 0) throw new Error(result.msg);
}

// uploadId: cancel only the upload sent with this X-Upload-ID; nothing happens when it is over.
export function cancelDownloadImage(uploadId?: string) {
  return http.post(
    '/api/download/image/cancel',
    undefined,
    uploadId ? { headers: { 'X-Upload-ID': uploadId } } : undefined
  );
}

export function statusImage() {
  return http.get<ImageDownloadStatus>('/api/download/image/status');
}

export function imageEnabled() {
  return http.get<{ enabled: boolean }>('/api/download/image/enabled');
}

type ImageDownloadStatus = {
  downloadedBytes: number;
  totalBytes: number;
  bytesPerSecond: number;
  status: string;
  file: string;
  percentage: string;
  // Why the last download failed (status "failed"), as the device reports it.
  error?: string;
  // The running download is a BitTorrent one (file is then its name, not a URL).
  torrent?: boolean;
  // A torrent's metadata is being fetched (before its files are known).
  metadata?: boolean;
  // The helper is verifying saved pieces before fetching the missing ones.
  verifying?: boolean;
  // A torrent's swarm: connected peers, those sending to us, the most seeders a tracker knows of (-1: unknown).
  peers?: TorrentPeers;
  // The images of a torrent that offers several, while it waits for a choice.
  choices?: TorrentChoice[];
};

export type TorrentPeers = {
  connected: number;
  sending: number;
  seeds: number;
};

export type TorrentChoice = {
  index: number;
  // The file's path in the torrent; name: the name it gets among the images.
  path: string;
  name: string;
  size: number;
};
