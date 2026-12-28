import { Switch } from 'antd';
import { useAtom } from 'jotai';
import { useTranslation } from 'react-i18next';

import * as storage from '@/lib/localstorage.ts';
import { menuInTitleAtom } from '@/jotai/settings.ts';
import { SettingRow } from '@/components/ui/settings.tsx';

export const MenuInTitle = () => {
  const { t } = useTranslation();
  const [inTitle, setInTitle] = useAtom(menuInTitleAtom);

  function update(next: boolean) {
    setInTitle(next);
    storage.setMenuInTitle(next);
  }

  return (
    <SettingRow
      label={t('settings.appearance.menuBar.inTitle')}
      description={t('settings.appearance.menuBar.inTitleDesc')}
      htmlFor="appearance-menu-in-title"
    >
      <Switch
        id="appearance-menu-in-title"
        aria-describedby="appearance-menu-in-title-description"
        checked={inTitle}
        onChange={update}
      />
    </SettingRow>
  );
};
