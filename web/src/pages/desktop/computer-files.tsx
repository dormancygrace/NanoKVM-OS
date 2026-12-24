import { useEffect, useState } from 'react';
import { Button, message, Progress } from 'antd';
import { CircleAlertIcon, CircleCheckIcon, UploadIcon, XIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { maxComputerFiles, type FileTransfer } from '@/lib/computer-files.ts';
import { layer } from '@/lib/layers.ts';
import { useComputerAgent } from '@/hooks/useComputerAgent.ts';
import {
  cancelComputerTransfer,
  dismissComputerTransfer,
  sendToDownloads,
  useComputerTransfer
} from '@/hooks/useComputerTransfer.ts';
import { useResponsiveDevice } from '@/hooks/useResponsiveDevice.ts';
import { IconButton } from '@/components/ui/settings.tsx';

import { CopiedCard } from './computer-clipboard.tsx';

const hasFiles = (event: DragEvent) => event.dataTransfer?.types.includes('Files') ?? false;

// Files dropped on the remote screen go to the computer, and how far the ones
// on their way are.
export const ComputerFiles = () => {
  const { t } = useTranslation();
  const { files: available, exchange } = useComputerAgent();
  const transfer = useComputerTransfer();
  const device = useResponsiveDevice();
  const running = Boolean(transfer && !transfer.ended);
  const [dragging, setDragging] = useState(false);

  useEffect(() => {
    if (!available) return;
    // A place of its own for files (a disk image, a file browser) has taken
    // the event by the time it gets here.
    const over = (event: DragEvent) => {
      if (!hasFiles(event)) return;
      if (event.defaultPrevented) return setDragging(false);
      event.preventDefault();
      if (event.dataTransfer) event.dataTransfer.dropEffect = running ? 'none' : 'copy';
      setDragging(!running);
    };
    const leave = (event: DragEvent) => {
      // null: out of the window
      if (!event.relatedTarget) setDragging(false);
    };
    const drop = (event: DragEvent) => {
      setDragging(false);
      if (!hasFiles(event) || event.defaultPrevented) return;
      event.preventDefault();
      const items = [...(event.dataTransfer?.items ?? [])].filter((item) => item.kind === 'file');
      const files = items
        .filter((item) => !item.webkitGetAsEntry()?.isDirectory)
        .flatMap((item) => item.getAsFile() ?? []);
      if (files.length < items.length) message.warning(t('computer.transfer.noFolders'));
      if (files.length > maxComputerFiles)
        message.error(t('computer.transfer.tooMany', { count: maxComputerFiles }));
      else sendToDownloads(files, exchange);
    };
    window.addEventListener('dragover', over);
    window.addEventListener('dragleave', leave);
    window.addEventListener('drop', drop);
    return () => {
      window.removeEventListener('dragover', over);
      window.removeEventListener('dragleave', leave);
      window.removeEventListener('drop', drop);
      setDragging(false);
    };
  }, [available, exchange, running, t]);

  return (
    <>
      <div
        className="fixed flex w-[min(340px,calc(100vw-2rem))] flex-col gap-2"
        style={{
          zIndex: layer.computerFiles,
          // clear of a phone's bar
          right: device.isPhoneLandscape ? 'calc(72px + env(safe-area-inset-right))' : 16,
          bottom: device.isMobilePortrait ? 'calc(72px + env(safe-area-inset-bottom))' : 16
        }}
      >
        <CopiedCard />
        {transfer && <TransferCard transfer={transfer} />}
      </div>
      {dragging && (
        <div
          className="pointer-events-none fixed inset-0 flex items-center justify-center bg-black/60"
          style={{ zIndex: layer.computerDrop }}
        >
          <div className="border-accent text-fg bg-panel rounded-panel flex items-center gap-3 border-2 border-dashed px-8 py-6 text-lg">
            <UploadIcon size={24} aria-hidden />
            {t('computer.dropHere')}
          </div>
        </div>
      )}
    </>
  );
};

const TransferCard = ({ transfer }: { transfer: FileTransfer }) => {
  const { t } = useTranslation();
  const { files, ended, error, target, waiting } = transfer;
  const size = files.reduce((sum, file) => sum + file.size, 0);
  const sent = files.reduce((sum, file) => sum + file.sent, 0);
  const done = files.filter((file) => file.state === 'ok').length;
  const cancelled = files.some((file) => file.state === 'cancelled');
  const title = waiting
    ? t('computer.transfer.waiting')
    : !ended
      ? target === 'text'
        ? t('computer.transfer.sendingText')
        : t('computer.transfer.sending', { done, count: files.length })
      : done === files.length && !error
        ? t(target === 'downloads' ? 'computer.transfer.sent' : 'computer.transfer.placed')
        : transfer.placed === 'kept'
          ? t('computer.transfer.kept')
          : cancelled
            ? t('computer.transfer.cancelled')
            : t('computer.transfer.failed');
  return (
    <section
      aria-label={t('computer.sendFiles')}
      className="border-line bg-panel text-fg rounded-panel border p-3 text-sm shadow-lg shadow-black/30"
    >
      <div className="flex items-center justify-between gap-2">
        <span role="status" className="min-w-0 font-medium">
          {title}
        </span>
        {ended ? (
          <IconButton
            label={t('computer.close')}
            icon={<XIcon size={16} />}
            onClick={dismissComputerTransfer}
          />
        ) : (
          <Button size="small" onClick={cancelComputerTransfer}>
            {t('computer.transfer.cancel')}
          </Button>
        )}
      </div>
      {!ended && (
        <Progress
          size="small"
          percent={size ? Math.floor((sent / size) * 100) : 0}
          aria-label={title}
        />
      )}
      {error && (
        <p className="text-danger mt-1 mb-0 text-xs">{t(`computer.transfer.errors.${error}`)}</p>
      )}
      {target !== 'text' && (
        <ul className="m-0 mt-2 max-h-40 list-none space-y-1.5 overflow-y-auto p-0 text-xs">
          {files.map((file, index) => (
            <li key={index} className="flex items-start gap-2">
              {file.state === 'ok' ? (
                <CircleCheckIcon size={14} className="text-success mt-0.5 shrink-0" aria-hidden />
              ) : file.state === 'failed' ? (
                <CircleAlertIcon size={14} className="text-danger mt-0.5 shrink-0" aria-hidden />
              ) : (
                <UploadIcon size={14} className="text-fg-muted mt-0.5 shrink-0" aria-hidden />
              )}
              {/* Once it is there: where the computer saved it, under what name. */}
              <span className="text-fg-muted min-w-0 break-all">
                {(target === 'downloads' && file.path) || file.name}
              </span>
            </li>
          ))}
        </ul>
      )}
    </section>
  );
};
