import { useEffect, useEffectEvent } from 'react';
import { notification } from 'antd';
import { useSetAtom } from 'jotai';
import { useTranslation } from 'react-i18next';

import { downloadBlob } from '@/lib/download.ts';
import { getBaseUrl } from '@/lib/service.ts';
import { printReceiverAtom } from '@/jotai/printer.ts';

export function BrowserPrinter() {
  const [notice, holder] = notification.useNotification();
  const setStatus = useSetAtom(printReceiverAtom);
  const { t } = useTranslation();

  const showDownload = useEffectEvent((blob: Blob, name: string) => {
    // The browser may ask permission for automatic downloads. Keep the latest
    // document in this tab so the user can download it with an explicit click.
    notice.info({
      key: 'usb-print',
      message: name,
      description: (
        <button onClick={() => downloadBlob(blob, name)}>
          {t('settings.usb.userDisk.files.download')}
        </button>
      ),
      duration: 0
    });
  });

  useEffect(() => {
    let active = true;
    let timer: number;
    let socket: WebSocket;

    function connect() {
      socket = new WebSocket(getBaseUrl('ws') + '/api/vm/usb/printer/receive');
      socket.binaryType = 'arraybuffer';
      let job: { id: string; size: number; received: number; parts: ArrayBuffer[] } | undefined;
      socket.onmessage = ({ data }: MessageEvent<string | ArrayBuffer>) => {
        if (typeof data === 'string') {
          if (data === 'ready' && !job) return setStatus('ready');
          const start = /^print (\d+) (\d+)$/.exec(data);
          if (!start || job || +start[2] < 1 || +start[2] > 16 * 1024 * 1024) {
            socket.close(4000, 'Invalid print job');
            return;
          }
          job = { id: start[1], size: +start[2], received: 0, parts: [] };
          return;
        }
        if (!job || job.received + data.byteLength > job.size) {
          socket.close(4000, 'Invalid print data');
          return;
        }
        job.parts.push(data);
        job.received += data.byteLength;
        if (job.received !== job.size) return;
        const blob = new Blob(job.parts, { type: 'application/pdf' });
        const name = 'NanoKVM-' + new Date().toISOString().replace(/:/g, '-') + '.pdf';
        downloadBlob(blob, name);
        socket.send('received ' + job.id);
        job = undefined;
        showDownload(blob, name);
      };
      socket.onclose = (event) => {
        job = undefined;
        if (!active) return;
        setStatus(event.code === 1013 ? 'standby' : 'offline');
        timer = window.setTimeout(connect, 4000);
      };
    }

    connect();
    return () => {
      active = false;
      window.clearTimeout(timer);
      socket.onmessage = null;
      socket.close();
      setStatus('offline');
    };
  }, [setStatus]);

  return holder;
}
