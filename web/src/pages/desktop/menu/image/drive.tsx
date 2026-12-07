import { useCallback, useEffect, useRef, useState } from 'react';
import { Alert, Divider, Segmented, Select } from 'antd';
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
  status: api.MountedImages | null;
  onRefresh: () => Promise<void>;
};

// Keep every panel mounted: a browser ISO's WebSocket must outlive a drive switch.
export const ImageDrive = ({ drive, isOpen, onMounted, status, onRefresh }: Props) => {
  const { t } = useTranslation();
  const mountedImages = status?.drives ?? [''];
  const isMounted = !!mountedImages[drive];
  const remoteAvailable = status?.remoteAvailable[drive] !== false;
  const available = status?.available[drive] !== false;
  const [source, setSource] = useState('device');
  const [remoteConnected, setRemoteConnected] = useState(false);
  const [netbootEnabled, setNetbootEnabled] = useState(false);
  const [mode, setMode] = useState('cd-rom');

  useEffect(() => {
    onMounted(drive, isMounted || remoteConnected || netbootEnabled);
  }, [drive, isMounted, remoteConnected, netbootEnabled, onMounted]);

  useEffect(() => {
    if (!isOpen || !isMounted) return;
    const cdrom = status?.cdroms[drive];
    if (cdrom !== undefined) {
      setMode(cdrom === 1 ? 'cd-rom' : 'mass-storage');
      return;
    }
    // Only a legacy single-drive server needs a separate mode read, on open.
    let disposed = false;
    api
      .getCdRom(drive)
      .then((rsp) => {
        if (!disposed && rsp.code === 0) setMode(rsp.data.cdrom === 1 ? 'cd-rom' : 'mass-storage');
      })
      .catch(() => {});
    return () => {
      disposed = true;
    };
  }, [drive, isOpen, isMounted, status]);

  const remoteState = useRef(false);
  const netbootState = useRef(false);
  const onConnected = useCallback(
    (connected: boolean) => {
      setRemoteConnected(connected);
      if (remoteState.current !== connected) {
        remoteState.current = connected;
        onRefresh();
      }
    },
    [onRefresh]
  );
  const onEnabled = useCallback(
    (enabled: boolean) => {
      setNetbootEnabled(enabled);
      if (netbootState.current !== enabled) {
        netbootState.current = enabled;
        onRefresh();
      }
    },
    [onRefresh]
  );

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
          { value: 'browser', label: t('image.remote.browser'), disabled: !remoteAvailable },
          { value: 'url', label: t('image.remote.url'), disabled: !remoteAvailable },
          { value: 'network', label: t('image.netboot.tab') }
        ]}
      />
      {!remoteAvailable && <Alert type="info" showIcon title={t('image.remote.rebootRequired')} />}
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
          onConnected={onConnected}
          available={available && remoteAvailable}
        />
      </div>
      <div style={{ display: source === 'network' ? undefined : 'none' }}>
        <Netboot drive={drive} isOpen={isOpen} onEnabled={onEnabled} />
      </div>
      {netbootEnabled && source !== 'network' && (
        <span className="text-sm text-neutral-400">{t('image.netboot.inUse')}</span>
      )}
      <div style={{ display: source === 'device' ? undefined : 'none' }}>
        <Divider style={{ margin: '0 0 24px' }} />
        <Images
          drive={drive}
          disabled={!available || remoteConnected || netbootEnabled}
          isOpen={isOpen}
          cdrom={mode === 'cd-rom'}
          mountedImages={mountedImages}
          onRefresh={onRefresh}
        />
      </div>
    </div>
  );
};
