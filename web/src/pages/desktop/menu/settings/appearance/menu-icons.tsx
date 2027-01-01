import { useAuth } from '@/contexts/auth.ts';
import { Button, Switch } from 'antd';
import { useAtom } from 'jotai';
import {
  DiscIcon,
  FileJsonIcon,
  KeyboardIcon,
  LogsIcon,
  MaximizeIcon,
  MonitorUpIcon,
  MouseIcon,
  NetworkIcon,
  PowerIcon,
  SunMoonIcon,
  TerminalSquareIcon,
  VideoIcon,
  XIcon
} from 'lucide-react';
import { useTranslation } from 'react-i18next';

import * as ls from '@/lib/localstorage.ts';
import { menuDisabledItemsAtom } from '@/jotai/settings.ts';
import { CtrlAltDel } from '@/components/icons/ctrl-alt-del.tsx';
import { Robot } from '@/components/icons/robot.tsx';
import { Fold } from '@/components/ui/settings.tsx';

export const MenuIcons = () => {
  const { t } = useTranslation();
  const { account } = useAuth();

  const [menuDisabledItems, setMenuDisabledItems] = useAtom(menuDisabledItemsAtom);

  const items = [
    { key: 'keyboard', icon: <KeyboardIcon size={16} /> },
    { key: 'ctrl-alt-del', icon: <CtrlAltDel size={16} />, label: 'keyboard.ctrlAltDel.title' },
    { key: 'mouse', icon: <MouseIcon size={16} /> },
    { key: 'computer', icon: <MonitorUpIcon size={16} /> },
    { key: 'image', icon: <DiscIcon size={16} /> },
    { key: 'terminal', icon: <TerminalSquareIcon size={16} /> },
    { key: 'computer-log', icon: <LogsIcon size={16} />, label: 'computerLog.title' },
    { key: 'script', icon: <FileJsonIcon size={16} /> },
    { key: 'wol', icon: <NetworkIcon size={16} /> },
    { key: 'picoclaw', icon: <Robot size={16} /> },
    { key: 'recorder', icon: <VideoIcon size={16} /> },
    { key: 'power', icon: <PowerIcon size={16} /> },
    { key: 'theme', icon: <SunMoonIcon size={16} />, label: 'settings.appearance.theme' },
    { key: 'fullscreen', icon: <MaximizeIcon size={16} />, label: 'fullscreen.toggle' },
    { key: 'collapse', icon: <XIcon size={16} />, label: 'menu.collapse' }
  ].filter(
    (item) =>
      account.role === 'admin' ||
      !['image', 'terminal', 'computer-log', 'script', 'picoclaw'].includes(item.key)
  );

  function updateItems(key: string) {
    const exist = menuDisabledItems.includes(key);

    const newItems = exist
      ? menuDisabledItems.filter((item) => item !== key)
      : [...menuDisabledItems, key];

    setMenuDisabledItems(newItems);
    ls.setMenuDisabledItems(newItems);
  }

  const hidden = items.filter((item) => menuDisabledItems.includes(item.key)).length;

  function showAll() {
    // Only the items offered here: the others stay as they are.
    const offered = new Set(items.map((item) => item.key));
    const newItems = menuDisabledItems.filter((key) => !offered.has(key));
    setMenuDisabledItems(newItems);
    ls.setMenuDisabledItems(newItems);
  }

  // Folded: most people never change the buttons.
  return (
    <Fold
      title={
        hidden > 0
          ? `${t('settings.appearance.menuBar.icons')} · ${t('settings.appearance.menuBar.hiddenCount', { count: hidden })}`
          : t('settings.appearance.menuBar.icons')
      }
    >
      <p className="text-fg-muted m-0 text-xs">{t('settings.appearance.menuBar.iconsDesc')}</p>
      <ul className="divide-line m-0 list-none divide-y p-0">
        {items.map((item) => (
          <li key={item.key} className="flex items-center justify-between gap-3 py-2.5">
            <div className="text-fg-muted flex min-w-0 items-center gap-2">
              {item.icon}
              <span className="text-fg">{item.label ? t(item.label) : t(`${item.key}.title`)}</span>
            </div>

            <Switch
              aria-label={item.label ? t(item.label) : t(`${item.key}.title`)}
              value={!menuDisabledItems.includes(item.key)}
              onChange={() => updateItems(item.key)}
            />
          </li>
        ))}
      </ul>
      {hidden > 0 && (
        <Button size="small" onClick={showAll}>
          {t('settings.appearance.menuBar.showAll')}
        </Button>
      )}
    </Fold>
  );
};
