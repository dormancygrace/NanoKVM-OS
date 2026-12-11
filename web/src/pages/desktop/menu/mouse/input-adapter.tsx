import { useAtom, useAtomValue } from 'jotai';
import { MousePointer2Icon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import {
  normalizeInputAdapterMode,
  resolveInputAdapter,
  type InputAdapterMode
} from '@/lib/input-adapter.ts';
import * as ls from '@/lib/localstorage.ts';
import { effectiveMouseModeAtom, inputAdapterAtom } from '@/jotai/mouse.ts';
import { MenuSubmenu } from '@/components/menu-item.tsx';
import { MenuOption, MenuRow } from '@/components/ui/menu.tsx';

const adapterModes: InputAdapterMode[] = ['auto', 'pointer-lock', 'touchpad'];

export const InputAdapter = () => {
  const { t } = useTranslation();
  const [inputAdapter, setInputAdapter] = useAtom(inputAdapterAtom);
  const mouseMode = useAtomValue(effectiveMouseModeAtom);
  const effectiveAdapter = resolveInputAdapter(
    inputAdapter,
    mouseMode === 'relative' ? 'relative' : 'absolute'
  );

  function updateInputAdapter(mode: InputAdapterMode) {
    setInputAdapter(mode);
    ls.setInputAdapter(mode);
  }

  const content = (
    <>
      {adapterModes.map((mode) => {
        const normalizedMode = normalizeInputAdapterMode(mode);
        const selected = inputAdapter === normalizedMode;
        const label = t(`mouse.inputAdapter.${normalizedMode}`);
        const suffix =
          normalizedMode === 'auto' ? ` (${t(`mouse.inputAdapter.${effectiveAdapter}`)})` : '';

        return (
          <MenuOption
            key={normalizedMode}
            checked={selected}
            onClick={() => updateInputAdapter(normalizedMode)}
          >
            {label}
            {suffix}
          </MenuOption>
        );
      })}
    </>
  );

  return (
    <MenuSubmenu
      title={t('mouse.inputAdapter.title')}
      content={content}
      popoverProps={{ placement: 'rightTop', arrow: false, align: { offset: [14, 0] } }}
    >
      <MenuRow icon={<MousePointer2Icon size={18} />}>{t('mouse.inputAdapter.title')}</MenuRow>
    </MenuSubmenu>
  );
};
