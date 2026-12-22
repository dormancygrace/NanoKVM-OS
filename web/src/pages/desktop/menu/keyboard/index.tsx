import { useContext } from 'react';
import { useAuth } from '@/contexts/auth.ts';
import { useAtom } from 'jotai';
import { EllipsisIcon, KeyboardIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { releasePointerMenuFocus } from '@/lib/menu-focus.ts';
import { isKeyboardOpenAtom } from '@/jotai/keyboard.ts';
import { MenuItem } from '@/components/menu-item.tsx';
import { MobileMenuItemContext } from '@/components/mobile-menu-context.ts';

import { HostOsControl } from '../host-os-control.tsx';
import { LeaderKey } from './leader-key.tsx';
import { MediaKeys } from './media-keys.tsx';
import { Paste } from './paste.tsx';
import { Sequences } from './sequences.tsx';
import { Shortcuts } from './shortcuts';
import { VirtualKeyboard } from './virtual-keyboard.tsx';

export const Keyboard = ({ quickAccess = false }: { quickAccess?: boolean }) => {
  const { t } = useTranslation();
  const { account } = useAuth();
  const [isKeyboardOpen, setKeyboardOpen] = useAtom(isKeyboardOpenAtom);
  const { onRequestMobileMenuDismiss } = useContext(MobileMenuItemContext);

  const content = (
    <div className="flex flex-col space-y-1">
      <Paste />
      <VirtualKeyboard />
      <Shortcuts />
      <Sequences />
      <MediaKeys />
      {account.role === 'admin' && <LeaderKey />}
      <HostOsControl />
    </div>
  );

  return (
    <>
      {quickAccess && (
        <button
          type="button"
          aria-label={t('keyboard.virtual')}
          aria-pressed={isKeyboardOpen}
          className="nanokvm-button-base hover:text-fg-strong text-fg hover:bg-tint/10 aria-pressed:bg-tint/10 aria-pressed:text-active rounded-control flex size-10 shrink-0 items-center justify-center"
          onClick={(event) => {
            releasePointerMenuFocus(event);
            setKeyboardOpen((open) => !open);
            onRequestMobileMenuDismiss?.();
          }}
        >
          <KeyboardIcon size={18} />
        </button>
      )}
      <MenuItem
        title={t(quickAccess ? 'keyboard.more' : 'keyboard.title')}
        icon={quickAccess ? <EllipsisIcon size={18} /> : <KeyboardIcon size={18} />}
        content={content}
      />
    </>
  );
};
