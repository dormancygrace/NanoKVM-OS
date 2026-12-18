import { useEffect, useState } from 'react';
import { Modal } from 'antd';
import { useSetAtom } from 'jotai';
import { SquareTerminalIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { keyboardLockAtom } from '@/jotai/keyboard.ts';
import { MenuRow } from '@/components/ui/menu.tsx';
import { openSerialTerminal } from '@/pages/terminal/launch.ts';
import { SerialProfilePicker } from '@/pages/terminal/serial-profile-picker.tsx';

export const SerialPort = () => {
  const { t } = useTranslation();
  const setKeyboardLock = useSetAtom(keyboardLockAtom);
  const [isModalOpen, setIsModalOpen] = useState(false);

  useEffect(() => {
    if (!isModalOpen) return;
    setKeyboardLock({ source: 'serial-port-modal', locked: true });
    return () => setKeyboardLock({ source: 'serial-port-modal', locked: false });
  }, [isModalOpen, setKeyboardLock]);

  return (
    <>
      <MenuRow icon={<SquareTerminalIcon size={16} />} onClick={() => setIsModalOpen(true)}>
        {t('terminal.serial')}
      </MenuRow>

      <Modal
        open={isModalOpen}
        title={t('terminal.serial')}
        footer={null}
        onCancel={() => setIsModalOpen(false)}
        width={800}
        destroyOnHidden
      >
        <SerialProfilePicker
          onConnect={(query) => {
            setIsModalOpen(false);
            openSerialTerminal(query);
          }}
        />
      </Modal>
    </>
  );
};
