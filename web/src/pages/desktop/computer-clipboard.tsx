import { Button, Input, message, Modal } from 'antd';
import { useSetAtom } from 'jotai';
import { DownloadIcon, XIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { copiedContentUrl, type CopiedFiles } from '@/api/computer-agent.ts';
import { writeClipboardText } from '@/lib/clipboard.ts';
import { keyboardLockAtom } from '@/jotai/keyboard.ts';
import { useClipboardProblem } from '@/hooks/useClipboardProblem.ts';
import { showCopied, useCopied } from '@/hooks/useComputerClipboard.ts';
import { IconButton } from '@/components/ui/settings.tsx';

// What was copied at the computer and is not in this browser's clipboard:
// files to download, and a text that the browser takes only after a click.
export const CopiedCard = () => {
  const { files } = useCopied();
  return (
    <>
      {files && <FilesCard files={files} />}
      <TextDialog />
    </>
  );
};

const FilesCard = ({ files }: { files: CopiedFiles }) => {
  const { t, i18n } = useTranslation();
  const more = files.count - files.names.length;
  return (
    <section
      aria-label={t('computer.copiedFiles.title')}
      className="border-line bg-panel text-fg rounded-panel border p-3 text-sm shadow-lg shadow-black/30"
    >
      <div className="flex items-center justify-between gap-2">
        <span role="status" className="min-w-0 font-medium">
          {t('computer.copiedFiles.title')}
          {files.size !== null && (
            <span className="text-fg-muted font-normal whitespace-nowrap">
              {' '}
              · {sizeText(files.size, i18n.language)}
            </span>
          )}
        </span>
        <IconButton
          label={t('computer.close')}
          icon={<XIcon size={16} />}
          onClick={() => showCopied({})}
        />
      </div>
      <ul className="text-fg-muted m-0 mt-1 max-h-24 list-none overflow-y-auto p-0 text-xs">
        {files.names.map((name, index) => (
          <li key={index} className="break-all">
            {name}
          </li>
        ))}
        {more > 0 && <li>{t('computer.copiedFiles.more', { count: more })}</li>}
      </ul>
      {files.access && (
        <p className="text-warning m-0 mt-2 text-xs">{t(`computer.copiedFiles.${files.access}`)}</p>
      )}
      <Button
        className="mt-2"
        size="small"
        type="primary"
        icon={<DownloadIcon size={14} />}
        href={copiedContentUrl(files.offer)}
        download={files.name}
      >
        {t('computer.copiedFiles.download')}
      </Button>
    </section>
  );
};

function sizeText(bytes: number, language: string) {
  const units = ['byte', 'kilobyte', 'megabyte', 'gigabyte', 'terabyte'];
  const step = Math.min(units.length - 1, Math.floor(Math.log2(Math.max(bytes, 1)) / 10));
  return new Intl.NumberFormat(language, {
    style: 'unit',
    unit: units[step],
    maximumFractionDigits: step > 1 ? 1 : 0
  }).format(bytes / 1024 ** step);
}

const TextDialog = () => {
  const { t } = useTranslation();
  const { text } = useCopied();
  const setKeyboardLock = useSetAtom(keyboardLockAtom);
  const problem = useClipboardProblem();
  return (
    <Modal
      open={text !== undefined}
      title={t('computer.fromComputer')}
      okText={t('computer.copy')}
      cancelText={t('computer.close')}
      onCancel={() => showCopied({})}
      onOk={() =>
        void writeClipboardText(text ?? '').then(
          () => {
            showCopied({});
            message.success(t('computer.copiedHere'));
          },
          () => problem('failed')
        )
      }
      afterOpenChange={(locked) => setKeyboardLock({ source: 'computer-clipboard', locked })}
    >
      <Input.TextArea readOnly value={text} autoSize={{ minRows: 4, maxRows: 12 }} />
    </Modal>
  );
};
