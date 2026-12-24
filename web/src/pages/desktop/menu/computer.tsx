import { useRef, useState } from 'react';
import { useAuth } from '@/contexts/auth.ts';
import { Divider, Input, message, Modal } from 'antd';
import { useSetAtom } from 'jotai';
import {
  ClipboardCopyIcon,
  ClipboardPasteIcon,
  FilesIcon,
  MonitorUpIcon,
  SquareTerminalIcon
} from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { readComputerClipboard, writeComputerClipboard } from '@/api/computer-agent.ts';
import { writeClipboardText } from '@/lib/clipboard.ts';
import { clipboardBytes, maxClipboardBytes, type ComputerAgent } from '@/lib/computer-agent.ts';
import { maxComputerFiles } from '@/lib/computer-files.ts';
import { keyboardLockAtom } from '@/jotai/keyboard.ts';
import { startComputerTransfer, useComputerTransfer } from '@/hooks/useComputerTransfer.ts';
import { MenuItem } from '@/components/menu-item.tsx';
import { MenuRow, MenuTitle } from '@/components/ui/menu.tsx';
import { openComputerTerminal } from '@/pages/terminal/launch.ts';

// The errors the server names (agent.cpp, clipboard_problem).
const problems = ['empty', 'denied', 'failed', 'unavailable', 'too long'];
const problemKey = (problem: string) =>
  `computer.clipboardErrors.${problems.includes(problem) ? problem.replace(' ', '') : 'failed'}`;

// What the program on the computer adds to the remote screen: the clipboard
// both ways, files, and a terminal. On the bar while the program is
// connected.
export const Computer = ({ agent }: { agent: ComputerAgent }) => {
  const { t } = useTranslation();
  const admin = useAuth().account.role === 'admin';
  const setKeyboardLock = useSetAtom(keyboardLockAtom);
  const transfer = useComputerTransfer();
  const picker = useRef<HTMLInputElement>(null);
  const [busy, setBusy] = useState(false);
  // The computer's text, when this browser would not take it by itself.
  const [text, setText] = useState('');
  const canReadHere = window.isSecureContext && Boolean(navigator.clipboard?.readText);

  const clipboard = async (action: () => Promise<void>) => {
    if (busy) return;
    setBusy(true);
    try {
      await action();
    } catch {
      message.error(t(problemKey('failed')));
    } finally {
      setBusy(false);
    }
  };

  const toComputer = () =>
    clipboard(async () => {
      let own: string;
      try {
        own = await navigator.clipboard.readText();
      } catch {
        message.error(t('keyboard.clipboardPermissionDenied'));
        return;
      }
      if (!own) {
        message.info(t('computer.ownClipboardEmpty'));
        return;
      }
      if (clipboardBytes(own) > maxClipboardBytes) {
        message.error(t(problemKey('too long')));
        return;
      }
      const rsp = await writeComputerClipboard(own);
      if (rsp.code === 0) message.success(t('computer.copiedThere'));
      else message.error(t(problemKey(rsp.msg)));
    });

  const fromComputer = () =>
    clipboard(async () => {
      const rsp = await readComputerClipboard();
      if (rsp.code !== 0) {
        if (rsp.msg === 'empty') message.info(t(problemKey('empty')));
        else message.error(t(problemKey(rsp.msg)));
        return;
      }
      try {
        await writeClipboardText(rsp.data.text);
        message.success(t('computer.copiedHere'));
      } catch {
        // Some browsers take text only right after a click.
        setText(rsp.data.text);
      }
      if (rsp.data.truncated) message.warning(t('computer.truncated'));
    });

  const send = (files: File[]) => {
    if (files.length > maxComputerFiles)
      message.error(t('computer.transfer.tooMany', { count: maxComputerFiles }));
    else startComputerTransfer(files);
  };

  const content = (
    <div className="min-w-[240px]">
      <MenuTitle>{t('computer.title')}</MenuTitle>
      <Divider style={{ margin: '10px 0 15px 0' }} />
      {agent.paste && canReadHere && (
        <MenuRow
          icon={<ClipboardPasteIcon size={18} />}
          disabled={busy}
          onClick={() => void toComputer()}
        >
          {t('computer.toComputer')}
        </MenuRow>
      )}
      {agent.read && (
        <MenuRow
          icon={<ClipboardCopyIcon size={18} />}
          disabled={busy}
          onClick={() => void fromComputer()}
        >
          {t('computer.fromComputer')}
        </MenuRow>
      )}
      {agent.files && (
        <MenuRow
          icon={<FilesIcon size={18} />}
          disabled={Boolean(transfer && !transfer.ended)}
          onClick={() => picker.current?.click()}
        >
          {t('computer.sendFiles')}
        </MenuRow>
      )}
      {admin && agent.terminal && (
        <MenuRow icon={<SquareTerminalIcon size={18} />} onClick={openComputerTerminal}>
          {t('computer.terminal')}
        </MenuRow>
      )}
      {agent.files && (
        <p className="text-fg-muted mt-2 mb-0 max-w-[260px] px-3 text-xs">
          {t('computer.dropHint')}
        </p>
      )}
    </div>
  );

  return (
    <>
      <MenuItem
        title={t('computer.title')}
        icon={<MonitorUpIcon size={18} />}
        content={content}
        fresh
      />
      {/* Outside the menu, which closes while the files are chosen. */}
      <input
        ref={picker}
        type="file"
        multiple
        hidden
        aria-label={t('computer.sendFiles')}
        onChange={(event) => {
          send([...(event.target.files ?? [])]);
          // the same file can be chosen again
          event.target.value = '';
        }}
      />
      <Modal
        open={text !== ''}
        title={t('computer.fromComputer')}
        okText={t('computer.copy')}
        cancelText={t('computer.close')}
        onCancel={() => setText('')}
        onOk={() =>
          void writeClipboardText(text).then(
            () => {
              setText('');
              message.success(t('computer.copiedHere'));
            },
            () => message.error(t(problemKey('failed')))
          )
        }
        afterOpenChange={(locked) => setKeyboardLock({ source: 'computer-clipboard', locked })}
      >
        <Input.TextArea readOnly value={text} autoSize={{ minRows: 4, maxRows: 12 }} />
      </Modal>
    </>
  );
};
