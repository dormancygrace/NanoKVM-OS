import { Segmented } from 'antd';
import { useAtom } from 'jotai';
import { useTranslation } from 'react-i18next';

import * as storage from '@/lib/localstorage.ts';
import { menuPresets, type MenuPreset } from '@/lib/menu-presets.ts';
import { menuPresetAtom } from '@/jotai/settings.ts';
import { SettingRow } from '@/components/ui/settings.tsx';

// Which buttons are on the console bar at once; the More button of the bar
// shows the others.
export const MenuPresetSetting = () => {
  const { t } = useTranslation('translation', { keyPrefix: 'settings.appearance.menuBar.preset' });
  const [preset, setPreset] = useAtom(menuPresetAtom);

  function change(next: MenuPreset) {
    if (next === preset) return;
    setPreset(next);
    storage.setMenuPreset(next);
  }

  return (
    <SettingRow label={t('title')} description={t(`${preset}Desc`)}>
      <Segmented<MenuPreset>
        aria-label={t('title')}
        value={preset}
        options={menuPresets.map((value) => ({ value, label: t(value) }))}
        onChange={change}
      />
    </SettingRow>
  );
};
