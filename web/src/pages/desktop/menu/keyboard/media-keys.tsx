import { useEffect, useState, useSyncExternalStore } from 'react';
import type { ReactNode } from 'react';
import { Alert, Button, Divider, message, Modal, Tooltip } from 'antd';
import { useAtomValue, useSetAtom } from 'jotai';
import {
  ArrowLeftIcon,
  ArrowRightIcon,
  BookmarkIcon,
  HouseIcon,
  MoonIcon,
  MusicIcon,
  PlayIcon,
  PowerIcon,
  RefreshCwIcon,
  SearchIcon,
  SkipBackIcon,
  SkipForwardIcon,
  SquareIcon,
  SunDimIcon,
  SunIcon,
  SunriseIcon,
  Volume1Icon,
  Volume2Icon,
  VolumeXIcon,
  XIcon
} from 'lucide-react';
import { useTranslation } from 'react-i18next';

import * as api from '@/api/hid.ts';
import { getAppliedCapabilities, subscribeCapabilities } from '@/lib/hid-capabilities.ts';
import { showRequestError } from '@/lib/show-request-error.ts';
import { hostOsAtom, keyboardLockAtom } from '@/jotai/keyboard.ts';
import { usbInputAtom } from '@/jotai/usb-input.ts';
import { confirmAction } from '@/components/ui/confirm.ts';
import { MenuRow } from '@/components/ui/menu.tsx';

const inputOwnerRequiredCode = -4;

type Key = { code: string; icon?: ReactNode };

const browserKeys: Key[] = [
  { code: 'BrowserBack', icon: <ArrowLeftIcon size={16} /> },
  { code: 'BrowserForward', icon: <ArrowRightIcon size={16} /> },
  { code: 'BrowserRefresh', icon: <RefreshCwIcon size={16} /> },
  { code: 'BrowserStop', icon: <XIcon size={16} /> },
  { code: 'BrowserHome', icon: <HouseIcon size={16} /> },
  { code: 'BrowserSearch', icon: <SearchIcon size={16} /> },
  { code: 'BrowserFavorites', icon: <BookmarkIcon size={16} /> }
];

const mediaKeys: Key[][] = [
  [
    { code: 'MediaTrackPrevious', icon: <SkipBackIcon size={16} /> },
    { code: 'MediaPlayPause', icon: <PlayIcon size={16} /> },
    { code: 'MediaStop', icon: <SquareIcon size={14} /> },
    { code: 'MediaTrackNext', icon: <SkipForwardIcon size={16} /> }
  ],
  [
    { code: 'AudioVolumeMute', icon: <VolumeXIcon size={16} /> },
    { code: 'AudioVolumeDown', icon: <Volume1Icon size={16} /> },
    { code: 'AudioVolumeUp', icon: <Volume2Icon size={16} /> }
  ],
  [
    { code: 'BrightnessDown', icon: <SunDimIcon size={16} /> },
    { code: 'BrightnessUp', icon: <SunIcon size={16} /> }
  ]
];

const systemKeys: Key[] = [
  { code: 'Sleep', icon: <MoonIcon size={16} /> },
  { code: 'WakeUp', icon: <SunriseIcon size={16} /> },
  { code: 'Power', icon: <PowerIcon size={16} /> }
];

export const MediaKeys = () => {
  const { t } = useTranslation();
  const setKeyboardLock = useSetAtom(keyboardLockAtom);
  const mac = useAtomValue(hostOsAtom) === 'mac';
  const { keyboard } = useAtomValue(usbInputAtom);
  const lockKeys: Key[] = [
    { code: 'CapsLock' },
    { code: mac ? 'Clear' : 'NumLock' },
    ...(!mac ? [{ code: 'ScrollLock' }] : [])
  ];

  const [isModalOpen, setIsModalOpen] = useState(false);
  // Follows the applied USB profile while the dialog is open (any viewer's change).
  const capabilities = useSyncExternalStore(subscribeCapabilities, getAppliedCapabilities);
  const available = capabilities ? capabilities.mediaKeys : null;
  const [busy, setBusy] = useState('');

  // The toolbar can drop this menu with the dialog open: no close event comes then.
  useEffect(
    () => () => setKeyboardLock({ source: 'media-keys', locked: false }),
    [setKeyboardLock]
  );

  function afterOpenChange(open: boolean) {
    setKeyboardLock({ source: 'media-keys', locked: open });
  }

  async function press(code: string) {
    if (code === 'Power') {
      const ok = await confirmAction({
        title: t('keyboard.mediaKeys.power.confirmTitle'),
        content: t('keyboard.mediaKeys.power.confirm'),
        okText: t('keyboard.mediaKeys.keys.Power'),
        danger: true
      });
      if (!ok) return;
    }
    setBusy(code);
    try {
      const rsp = await api.pressPanelKey(code);
      if (rsp.code === inputOwnerRequiredCode) {
        void message.error(t('keyboard.sequences.notController'));
      } else if (rsp.code !== 0) {
        showRequestError(rsp, 'keyboard.mediaKeys.failed');
      }
    } catch (error) {
      showRequestError(error, 'keyboard.mediaKeys.failed');
    }
    setBusy('');
  }

  function button({ code, icon }: Key, enabled: boolean) {
    const title = t(`keyboard.mediaKeys.keys.${code}`);
    return (
      <Tooltip key={code} title={title}>
        <Button
          aria-label={title}
          icon={icon}
          danger={code === 'Power'}
          loading={busy === code}
          disabled={!enabled || busy !== ''}
          onClick={() => press(code)}
        >
          {icon ? null : title}
        </Button>
      </Tooltip>
    );
  }

  return (
    <>
      <MenuRow icon={<MusicIcon size={18} />} onClick={() => setIsModalOpen(true)}>
        {t('keyboard.mediaKeys.title')}
      </MenuRow>

      <Modal
        open={isModalOpen}
        centered={false}
        footer={null}
        onCancel={() => setIsModalOpen(false)}
        afterOpenChange={afterOpenChange}
      >
        <div className="flex flex-col">
          <span className="text-xl">{t('keyboard.mediaKeys.title')}</span>
          <span className="text-fg-muted text-sm">{t('keyboard.mediaKeys.tips')}</span>
        </div>

        {available === false && (
          <Alert
            className="mt-3"
            type="info"
            showIcon
            message={t('keyboard.mediaKeys.unavailable')}
          />
        )}

        <Divider style={{ margin: '14px 0' }} />

        <div className="flex flex-col space-y-3">
          <span>{t('keyboard.mediaKeys.media')}</span>
          <div className="flex flex-wrap items-center gap-4">
            {mediaKeys.map((group, i) => (
              <div key={i} className="flex items-center gap-2">
                {group
                  .filter(({ code }) => !mac || code !== 'MediaStop')
                  .map((key) => button(key, available !== false))}
              </div>
            ))}
          </div>
        </div>

        <Divider style={{ margin: '14px 0' }} />

        <div className="flex flex-col space-y-3">
          <span>{t(mac ? 'keyboard.mediaKeys.macBrowser' : 'keyboard.mediaKeys.browser')}</span>
          <div className="flex flex-wrap items-center gap-2">
            {browserKeys.map((key) => button(key, mac ? keyboard : available !== false))}
          </div>
        </div>

        <Divider style={{ margin: '14px 0' }} />

        <div className="flex flex-col space-y-3">
          <span>{t('keyboard.mediaKeys.locks')}</span>
          <div className="flex flex-wrap items-center gap-2">
            {lockKeys.map((key) => button(key, keyboard))}
          </div>
        </div>

        <Divider style={{ margin: '14px 0' }} />

        <div className="flex flex-col space-y-3">
          <div className="flex flex-col">
            <span>{t('keyboard.mediaKeys.system')}</span>
            <span className="text-fg-muted text-xs">{t('keyboard.mediaKeys.systemDesc')}</span>
          </div>
          <div className="flex items-center gap-2">
            {systemKeys.map((key) => button(key, available !== false))}
          </div>
        </div>
      </Modal>
    </>
  );
};
