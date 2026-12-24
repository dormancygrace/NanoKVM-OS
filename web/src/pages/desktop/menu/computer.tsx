import { useRef, useState } from 'react';
import { useAuth } from '@/contexts/auth.ts';
import { Divider, message, Switch } from 'antd';
import { useAtom } from 'jotai';
import {
  ClipboardCopyIcon,
  ClipboardPasteIcon,
  FilesIcon,
  MonitorUpIcon,
  SquareTerminalIcon
} from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { readComputerClipboard } from '@/api/computer-agent.ts';
import { getOperatingSystem } from '@/lib/browser.ts';
import { differentKeys } from '@/lib/clipboard-keys.ts';
import { writeClipboardText } from '@/lib/clipboard.ts';
import { clipboardBytes, textLimit, type ComputerAgent } from '@/lib/computer-agent.ts';
import { maxComputerFiles } from '@/lib/computer-files.ts';
import { clipboardKeysAtom, clipboardKeysConvertedAtom } from '@/jotai/clipboard-keys.ts';
import { useClipboardProblem } from '@/hooks/useClipboardProblem.ts';
import {
  bringFromComputer,
  copiedText,
  putText,
  showCopied
} from '@/hooks/useComputerClipboard.ts';
import { sendToDownloads, useComputerTransfer } from '@/hooks/useComputerTransfer.ts';
import { MenuItem } from '@/components/menu-item.tsx';
import { MenuRow, MenuTitle } from '@/components/ui/menu.tsx';
import { openComputerTerminal } from '@/pages/terminal/launch.ts';

// What the program on the computer adds to the remote screen: the clipboard
// both ways, files, and a terminal. On the bar while the program is
// connected.
export const Computer = ({ agent }: { agent: ComputerAgent }) => {
  const { t } = useTranslation();
  const admin = useAuth().account.role === 'admin';
  const transfer = useComputerTransfer();
  const picker = useRef<HTMLInputElement>(null);
  const [busy, setBusy] = useState(false);
  const [shared, setShared] = useAtom(clipboardKeysAtom);
  const [converted, setConverted] = useAtom(clipboardKeysConvertedAtom);
  const mac = getOperatingSystem() === 'macOS';
  const problem = useClipboardProblem();
  const canReadHere = window.isSecureContext && Boolean(navigator.clipboard?.readText);

  const clipboard = async (action: () => Promise<void>) => {
    if (busy) return;
    setBusy(true);
    try {
      await action();
    } catch {
      problem('failed');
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
      if (clipboardBytes(own) > textLimit(agent)) return problem('toolong');
      const result = await putText(own, true);
      if (result === 'ok') message.success(t('computer.copiedThere'));
      else if (result !== 'shown') problem(result);
    });

  const fromComputer = () =>
    clipboard(async () => {
      if (agent.exchange) {
        const result = await bringFromComputer(0);
        if (typeof result === 'object') return problem(result.problem);
        if (!result) return problem('empty');
        if (result === 'files') return;
        if (!copiedText()) message.success(t('computer.copiedHere'));
        if (result === 'truncated')
          message.warning(t('computer.truncated', { limit: t('computer.limitLong') }));
        return;
      }
      const rsp = await readComputerClipboard();
      if (rsp.code !== 0) return problem(rsp.msg);
      try {
        await writeClipboardText(rsp.data.text);
        message.success(t('computer.copiedHere'));
      } catch {
        // Some browsers take text only right after a click.
        showCopied({ text: rsp.data.text });
      }
      if (rsp.data.truncated)
        message.warning(t('computer.truncated', { limit: t('computer.limitShort') }));
    });

  const send = (files: File[]) => {
    if (files.length > maxComputerFiles)
      message.error(t('computer.transfer.tooMany', { count: maxComputerFiles }));
    else sendToDownloads(files, agent.exchange);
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
      {agent.exchange && (
        <KeySwitch
          label={t('computer.keys.shared', mac ? macKeys : pcKeys)}
          hint={t('computer.keys.sharedHint')}
          checked={shared}
          onChange={setShared}
        />
      )}
      {differentKeys(mac, agent.system) && (
        <KeySwitch
          label={t(
            'computer.keys.converted',
            mac ? { from: 'Cmd', to: 'Ctrl' } : { from: 'Ctrl', to: 'Cmd' }
          )}
          hint={t(mac ? 'computer.keys.convertedHintPc' : 'computer.keys.convertedHintMac')}
          checked={converted}
          onChange={setConverted}
        />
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
    </>
  );
};

const pcKeys = { copy: 'Ctrl+C', paste: 'Ctrl+V' };
const macKeys = { copy: 'Cmd+C', paste: 'Cmd+V' };

const KeySwitch = ({
  label,
  hint,
  checked,
  onChange
}: {
  label: string;
  hint: string;
  checked: boolean;
  onChange: (on: boolean) => void;
}) => (
  <div className="mt-2 max-w-[300px] px-3">
    <div className="flex items-center justify-between gap-4">
      <span>{label}</span>
      <Switch size="small" checked={checked} onChange={onChange} aria-label={label} />
    </div>
    <p className="text-fg-muted mt-1 mb-0 text-xs">{hint}</p>
  </div>
);
