import { useState, useSyncExternalStore } from 'react';
import type { ReactNode } from 'react';
import { Alert, Button, Divider, message, Modal, Tooltip } from 'antd';
import { useSetAtom } from 'jotai';
import {
  MoonIcon,
  MusicIcon,
  PlayIcon,
  PowerIcon,
  SkipBackIcon,
  SkipForwardIcon,
  SquareIcon,
  SunDimIcon,
  SunIcon,
  SunriseIcon,
  Volume1Icon,
  Volume2Icon,
  VolumeXIcon
} from 'lucide-react';
import { useTranslation } from 'react-i18next';

import * as api from '@/api/hid.ts';
import { getAppliedCapabilities, subscribeCapabilities } from '@/lib/hid-capabilities.ts';
import { keyboardLockAtom } from '@/jotai/keyboard.ts';
import { confirmAction } from '@/components/ui/confirm.ts';

// The keys of a multimedia keyboard: playback, volume and brightness (Consumer
// Control), and the system keys Sleep, Wake Up and Power. The NanoKVM sends
// them through its absolute pointer function, which the HID-only compatibility
// profile does not have; the modal says so instead of sending nothing.

const inputOwnerRequiredCode = -4;

type Key = { code: string; icon: ReactNode };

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

  const [isModalOpen, setIsModalOpen] = useState(false);
  // Follows the applied USB profile while the dialog is open (any viewer's change).
  const capabilities = useSyncExternalStore(subscribeCapabilities, getAppliedCapabilities);
  const available = capabilities ? capabilities.mediaKeys : null;
  const [busy, setBusy] = useState('');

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
      const rsp = await api.pressMediaKey(code);
      if (rsp.code === inputOwnerRequiredCode) {
        void message.error(t('keyboard.sequences.notController'));
      } else if (rsp.code !== 0) {
        void message.error(rsp.msg || t('keyboard.mediaKeys.failed'));
      }
    } catch {
      void message.error(t('keyboard.mediaKeys.failed'));
    }
    setBusy('');
  }

  const button = ({ code, icon }: Key) => (
    <Tooltip key={code} title={t(`keyboard.mediaKeys.keys.${code}`)}>
      <Button
        aria-label={t(`keyboard.mediaKeys.keys.${code}`)}
        icon={icon}
        danger={code === 'Power'}
        loading={busy === code}
        disabled={available === false || (busy !== '' && busy !== code)}
        onClick={() => press(code)}
      />
    </Tooltip>
  );

  return (
    <>
      <div
        className="flex cursor-pointer items-center space-x-2 rounded py-1 pr-5 pl-2 select-none hover:bg-neutral-700/70"
        onClick={() => setIsModalOpen(true)}
      >
        <MusicIcon size={18} />
        <span>{t('keyboard.mediaKeys.title')}</span>
      </div>

      <Modal
        open={isModalOpen}
        centered={false}
        footer={null}
        onCancel={() => setIsModalOpen(false)}
        afterOpenChange={afterOpenChange}
      >
        <div className="flex flex-col">
          <span className="text-xl">{t('keyboard.mediaKeys.title')}</span>
          <span className="text-sm text-neutral-600">{t('keyboard.mediaKeys.tips')}</span>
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
                {group.map(button)}
              </div>
            ))}
          </div>
        </div>

        <Divider style={{ margin: '14px 0' }} />

        <div className="flex flex-col space-y-3">
          <div className="flex flex-col">
            <span>{t('keyboard.mediaKeys.system')}</span>
            <span className="text-xs text-neutral-500">{t('keyboard.mediaKeys.systemDesc')}</span>
          </div>
          <div className="flex items-center gap-2">{systemKeys.map(button)}</div>
        </div>
      </Modal>
    </>
  );
};
