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
// image download's.
export function downloadTorrent(source: { magnet?: string; torrent?: string }) {
  return http.post('/api/download/torrent', {
    magnet: source.magnet ?? '',
    torrent: source.torrent ?? ''
  });
}

export async function checkImageUpload(file: File) {
  const result = await http.get('/api/download/file/check', { name: file.name, size: file.size });
  if (result.code !== 0) throw new Error(result.msg);
}

export function cancelDownloadImage() {
  return http.post('/api/download/image/cancel');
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
};
