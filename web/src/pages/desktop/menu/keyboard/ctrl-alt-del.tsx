import { useState } from 'react';
import { message } from 'antd';
import { useTranslation } from 'react-i18next';

import * as api from '@/api/hid.ts';
import { CtrlAltDel as CtrlAltDelIcon } from '@/components/icons/ctrl-alt-del.tsx';
import { MenuTooltip } from '@/components/menu-tooltip.tsx';
import { confirmAction } from '@/components/ui/confirm.ts';
import { MenuIconButton } from '@/components/ui/menu.tsx';

const inputOwnerRequiredCode = -4;

// Ctrl+Alt+Del in one click: the browser keeps the real keys to itself. The
// NanoKVM presses the keys (see Key sequences in the keyboard menu).
export const CtrlAltDel = () => {
  const { t } = useTranslation();
  const [busy, setBusy] = useState(false);

  async function send() {
    if (busy) return;
    // On a Linux text console the combination restarts the computer.
    const ok = await confirmAction({
      title: t('keyboard.ctrlAltDel.confirmTitle'),
      content: t('keyboard.ctrlAltDel.confirm'),
      okText: t('keyboard.sequences.send'),
      danger: true
    });
    if (!ok) return;
    setBusy(true);
    try {
      const rsp = await api.sendKeySequence('ctrl-alt-del');
      if (rsp.code === inputOwnerRequiredCode) {
        void message.error(t('keyboard.sequences.notController'));
      } else if (rsp.code !== 0) {
        void message.error(t('keyboard.sequences.failed'));
      }
    } catch {
      void message.error(t('keyboard.sequences.failed'));
    }
    setBusy(false);
  }

  return (
    <MenuTooltip title={t('keyboard.ctrlAltDel.send')}>
      <MenuIconButton
        label={t('keyboard.ctrlAltDel.send')}
        aria-busy={busy}
        className="aria-busy:opacity-50"
        onClick={() => void send()}
      >
        <CtrlAltDelIcon size={18} />
      </MenuIconButton>
    </MenuTooltip>
  );
};
