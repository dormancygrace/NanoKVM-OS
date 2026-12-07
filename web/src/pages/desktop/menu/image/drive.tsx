import { useEffect, useState } from 'react';
import { Divider, Segmented, Select } from 'antd';
import { DiscIcon, HardDriveIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import * as api from '@/api/storage.ts';

import { Images } from './images.tsx';
import { Netboot } from './netboot.tsx';
import { RemoteImage } from './remote.tsx';

type Props = {
  drive: number;
  isOpen: boolean;
  onMounted: (drive: number, mounted: boolean) => void;
};

// Keep every panel mounted: a browser ISO's WebSocket must outlive a drive switch.
export const ImageDrive = ({ drive, isOpen, onMounted }: Props) => {
  const { t } = useTranslation();
  const [isMounted, setIsMounted] = useState(false);
  const [source, setSource] = useState('device');
  const [remoteConnected, setRemoteConnected] = useState(false);
  const [netbootEnabled, setNetbootEnabled] = useState(false);
  const [mode, setMode] = useState('cd-rom');

  useEffect(() => {
    onMounted(drive, isMounted || remoteConnected || netbootEnabled);
  }, [drive, isMounted, remoteConnected, netbootEnabled, onMounted]);

  useEffect(() => {
    let disposed = false;
    Promise.all([api.getMountedImage(drive), api.getCdRom(drive)])
      .then(([mounted, cdrom]) => {
        if (disposed || mounted.code !== 0) return;
        const active = !!mounted.data?.file;
        setIsMounted(active);
        if (active && cdrom.code === 0) {
          setMode(cdrom.data?.cdrom === 1 ? 'cd-rom' : 'mass-storage');
        }
      })
      .catch(() => {});
    return () => {
      disposed = true;
    };
  }, [drive, isOpen, remoteConnected, netbootEnabled]);

  const modes = [
    {
      value: 'mass-storage',
      label: (
        <div className="flex items-center gap-1">
          <HardDriveIcon size={16} />
          <span>{t('image.massStorage')}</span>
        </div>
      )
    },
    {
      value: 'cd-rom',
      label: (
        <div className="flex items-center gap-1">
          <DiscIcon size={16} />
          <span>{t('image.cdrom')}</span>
        </div>
      )
    }
  ];

  return (
    <div className="flex flex-col gap-6">
      <Select
        aria-label={t('image.remote.source')}
        value={source}
        onChange={setSource}
        options={[
          { value: 'device', label: t('image.remote.device') },
          { value: 'browser', label: t('image.remote.browser') },
          { value: 'url', label: t('image.remote.url') },
          { value: 'network', label: t('image.netboot.tab') }
        ]}
      />
      <div
        className="flex flex-wrap items-center justify-between gap-2"
        style={{ display: source === 'device' ? undefined : 'none' }}
      >
        <span>{t('image.mountMode')}</span>
        <Segmented
          className="[&_.ant-segmented-group]:gap-2"
          value={mode}
          options={modes}
          disabled={isMounted || remoteConnected || netbootEnabled}
          onChange={setMode}
        />
      </div>
      <div style={{ display: source === 'browser' || source === 'url' ? undefined : 'none' }}>
        <RemoteImage
          drive={drive}
          isOpen={isOpen}
          source={source === 'url' ? 'url' : 'browser'}
          onConnected={setRemoteConnected}
        />
      </div>
      <div style={{ display: source === 'network' ? undefined : 'none' }}>
        <Netboot drive={drive} isOpen={isOpen} onEnabled={setNetbootEnabled} />
      </div>
      {netbootEnabled && source !== 'network' && (
        <span className="text-sm text-neutral-400">{t('image.netboot.inUse')}</span>
      )}
      <div style={{ display: source === 'device' ? undefined : 'none' }}>
        <Divider style={{ margin: '0 0 24px' }} />
        <Images
          drive={drive}
          disabled={remoteConnected || netbootEnabled}
          isOpen={isOpen}
          cdrom={mode === 'cd-rom'}
          setIsMounted={setIsMounted}
        />
      </div>
    </div>
  );
};
