import { useEffect, useState } from 'react';
import { useAuth } from '@/contexts/auth.ts';
import { Divider } from 'antd';
import { CommandIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import * as api from '@/api/hid.ts';
import { showRequestError } from '@/lib/show-request-error.ts';
import { MenuSubmenu } from '@/components/menu-item.tsx';
import { ScrollArea } from '@/components/ui/scroll-area';

import { Recorder } from './recorder.tsx';
import { Shortcut } from './shortcut.tsx';
import type { Shortcut as ShortcutInterface } from './types.ts';

export const Shortcuts = () => {
  const { t } = useTranslation();
  const { account } = useAuth();

  const [isOpen, setIsOpen] = useState(false);
  const [isRecording, setIsRecording] = useState(false);
  const [customShortcuts, setCustomShortcuts] = useState<ShortcutInterface[]>([]);

  const defaultShortcuts: ShortcutInterface[] = [
    {
      keys: [
        { code: 'MetaLeft', label: 'Win' },
        { code: 'Tab', label: 'Tab' }
      ]
    },
    {
      keys: [
        { code: 'ControlLeft', label: 'Ctrl' },
        { code: 'AltLeft', label: 'Alt' },
        { code: 'Delete', label: 'Del' }
      ]
    },
    // Keyboard layout switching on the remote computer. Outside full screen
    // the viewer's own system keeps Win+Space (Windows) and Ctrl+Space
    // (macOS), and Alt+Shift or Ctrl+Shift switch the viewer's layout too.
    {
      keys: [
        { code: 'MetaLeft', label: 'Win' },
        { code: 'Space', label: 'Space' }
      ]
    },
    {
      keys: [
        { code: 'AltLeft', label: 'Alt' },
        { code: 'ShiftLeft', label: 'Shift' }
      ]
    },
    {
      keys: [
        { code: 'ControlLeft', label: 'Ctrl' },
        { code: 'ShiftLeft', label: 'Shift' }
      ]
    },
    {
      keys: [
        { code: 'ControlLeft', label: 'Ctrl' },
        { code: 'Space', label: 'Space' }
      ]
    }
  ];

  useEffect(() => {
    getShortcuts();
  }, [isOpen]);

  async function getShortcuts() {
    try {
      const rsp = await api.getShortcuts();
      if (rsp.code !== 0) {
        showRequestError(rsp);
        return;
      }

      setCustomShortcuts(rsp.data.shortcuts);
    } catch (err) {
      showRequestError(err);
    }
  }

  async function addShortcut(shortcut: ShortcutInterface) {
    try {
      const rsp = await api.addShortcut(shortcut.keys);
      if (rsp.code !== 0) {
        showRequestError(rsp);
        return;
      }

      await getShortcuts();
    } catch (err) {
      showRequestError(err);
    }
  }

  async function delShortcut(shortcut: ShortcutInterface) {
    try {
      if (!shortcut.id) return;

      const rsp = await api.deleteShortcut(shortcut.id);
      if (rsp.code !== 0) {
        showRequestError(rsp);
        return;
      }

      await getShortcuts();
    } catch (err) {
      showRequestError(err);
    }
  }

  function handleOpenChange(open: boolean) {
    if (open) {
      setIsOpen(true);
      return;
    }
    if (isRecording) {
      return;
    }
    setIsOpen(false);
  }

  const content = (
    <ScrollArea className="max-w-[400px]" viewportClassName="max-h-[350px]">
      {/* custom shortcuts */}
      {customShortcuts.length > 0 && (
        <>
          {customShortcuts.map((shortcut) => (
            <Shortcut key={shortcut.id} shortcut={shortcut}></Shortcut>
          ))}

          <Divider style={{ margin: '5px 0 5px 0' }} />
        </>
      )}

      {/*  default shortcuts */}
      {defaultShortcuts.map((shortcut, index) => (
        <Shortcut key={index} shortcut={shortcut}></Shortcut>
      ))}

      <Divider style={{ margin: '5px 0 5px 0' }} />

      {account.role === 'admin' && (
        <Recorder
          shortcuts={customShortcuts}
          addShortcut={addShortcut}
          delShortcut={delShortcut}
          setIsRecording={setIsRecording}
        />
      )}
    </ScrollArea>
  );

  return (
    <MenuSubmenu
      title={t('keyboard.shortcut.title')}
      content={content}
      popoverProps={{
        trigger: 'hover',
        placement: 'rightTop',
        align: { offset: [14, 0] },
        open: isOpen,
        onOpenChange: handleOpenChange,
        arrow: false
      }}
      onBeforeLeave={() => !isRecording}
    >
      <div className="flex cursor-pointer items-center space-x-2 rounded py-1 pr-5 pl-2 select-none hover:bg-neutral-700/70">
        <CommandIcon size={18} />
        <span>{t('keyboard.shortcut.title')}</span>
      </div>
    </MenuSubmenu>
  );
};
