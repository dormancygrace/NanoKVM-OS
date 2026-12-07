import { useCallback, useEffect, useRef, useState } from 'react';
import { Alert, Divider, Modal, Segmented } from 'antd';
import clsx from 'clsx';
import { useSetAtom } from 'jotai';
import { DiscIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import * as api from '@/api/storage.ts';
import { usbCompositionChangedEvent } from '@/api/virtual-device.ts';
import { releasePointerMenuFocus } from '@/lib/menu-focus.ts';
import { showRequestError } from '@/lib/show-request-error.ts';
import { submenuOpenCountAtom } from '@/jotai/settings.ts';
import { useVirtualDisk } from '@/hooks/useVirtualDisk.ts';
import { MenuTooltip } from '@/components/menu-tooltip.tsx';
import { useDismissMobileMenu } from '@/components/mobile-menu-context.ts';

import { ImageDrive } from './drive.tsx';
import { Tips } from './tips.tsx';

type ImageProps = {
  tooltipPlacement?: 'top' | 'bottom' | 'left' | 'right';
  // Outside a toolbar: the title is shown beside the icon, and className
  // gives the button its size and shape.
  label?: boolean;
  className?: string;
};

export const Image = ({ tooltipPlacement = 'bottom', label = false, className }: ImageProps) => {
  const { t } = useTranslation();
  const setSubmenuOpenCount = useSetAtom(submenuOpenCountAtom);
  const dismissMobileMenu = useDismissMobileMenu();

  const diskEnabled = useVirtualDisk();
  const disabled = diskEnabled !== true;
  const openRef = useRef(false);
  const [isModalOpen, setIsModalOpen] = useState(false);
  const [isTooltipOpen, setIsTooltipOpen] = useState(false);
  const [drive, setDrive] = useState(0);
  const [knownEnabled, setKnownEnabled] = useState(false);
  const [status, setStatus] = useState<api.MountedImages | null>(null);
  const [visited, setVisited] = useState([true, false, false, false]);
  const [refreshMounted] = useState(() =>
    api.createImageDriveRefresher((data) => {
      setStatus(data);
      setDrive((current) => {
        if (current < data.driveCount && data.available[current]) return current;
        const available = data.available.indexOf(true);
        return available >= 0 ? available : Math.min(current, data.driveCount - 1);
      });
    }, showRequestError)
  );
  useEffect(() => {
    setVisited((previous) =>
      previous[drive] ? previous : previous.map((value, slot) => value || slot === drive)
    );
  }, [drive]);
  useEffect(() => {
    if (diskEnabled !== null) setKnownEnabled(diskEnabled);
    if (diskEnabled === true) refreshMounted();
  }, [diskEnabled, refreshMounted]);
  useEffect(() => {
    window.addEventListener('nanokvm:image-updated', refreshMounted);
    // Capability refreshes keep all session owners mounted. Disable the trigger
    // until live USB status confirms the result, including a failed Apply.
    window.addEventListener(usbCompositionChangedEvent, refreshMounted);
    return () => {
      window.removeEventListener('nanokvm:image-updated', refreshMounted);
      window.removeEventListener(usbCompositionChangedEvent, refreshMounted);
    };
  }, [refreshMounted]);
  const [mountedDrives, setMountedDrives] = useState([false, false, false, false]);
  const isMounted = mountedDrives.some(Boolean) || !!status?.drives.some(Boolean);
  const onMounted = useCallback((slot: number, mounted: boolean) => {
    setMountedDrives((previous) => {
      if (previous[slot] === mounted) return previous;
      return previous.map((value, i) => (i === slot ? mounted : value));
    });
  }, []);

  const toggleModal = useCallback(
    (open: boolean) => {
      if (open === openRef.current) return;
      openRef.current = open;
      setIsTooltipOpen(false);
      setIsModalOpen(open);
      setSubmenuOpenCount((count) => (open ? count + 1 : Math.max(0, count - 1)));
    },
    [setSubmenuOpenCount]
  );

  useEffect(() => {
    if (disabled) toggleModal(false);
  }, [disabled, toggleModal]);
  useEffect(
    () => () => {
      if (openRef.current) setSubmenuOpenCount((count) => Math.max(0, count - 1));
    },
    [setSubmenuOpenCount]
  );

  function openModal() {
    if (disabled) return;
    dismissMobileMenu();
    refreshMounted();
    toggleModal(true);
  }
  if (diskEnabled === false || (diskEnabled === null && !knownEnabled)) return null;

  return (
    <>
      <MenuTooltip
        title={t('image.title')}
        placement={tooltipPlacement}
        blocked={isModalOpen || label}
        open={!label && !isModalOpen && isTooltipOpen}
        onOpenChange={(open) => setIsTooltipOpen(open && !openRef.current)}
      >
        <div
          role="button"
          aria-label={t('image.title')}
          aria-disabled={disabled}
          tabIndex={disabled ? -1 : 0}
          className={clsx(
            label
              ? 'flex items-center gap-3 text-sm'
              : 'flex h-[30px] w-[30px] items-center justify-center rounded',
            disabled
              ? 'cursor-not-allowed text-neutral-600 opacity-45'
              : label
                ? ['cursor-pointer hover:bg-neutral-700/50', isMounted && 'text-blue-500']
                : [
                    'cursor-pointer hover:bg-neutral-700',
                    isMounted ? 'text-blue-500' : 'hover:text-fg-strong text-neutral-300'
                  ],
            className
          )}
          onClick={(event) => {
            releasePointerMenuFocus(event);
            openModal();
          }}
          onKeyDown={(event) => {
            if (event.key === 'Enter' || event.key === ' ') {
              event.preventDefault();
              openModal();
            }
          }}
        >
          <DiscIcon size={18} />
          {label && <span className="truncate">{t('image.title')}</span>}
        </div>
      </MenuTooltip>

      <Modal open={isModalOpen && !disabled} footer={null} onCancel={() => toggleModal(false)}>
        <div className="flex items-center space-x-1">
          <span className="text-xl font-bold">{t('image.title')}</span>
          <Tips />
        </div>

        <Divider style={{ margin: '24px 0' }} />

        <div className="flex flex-col gap-6">
          {status?.presented !== false &&
            status?.available.some((available, slot) => !available && !status.errors[slot]) && (
              <Alert type="info" showIcon title={t('image.drivesUnavailable')} />
            )}
          {status?.errors.some(Boolean) && (
            <Alert type="error" showIcon title={status.errors.filter(Boolean).join('; ')} />
          )}
          <div className="overflow-x-auto">
            <Segmented
              value={drive}
              onChange={(slot) => {
                setDrive(slot);
                setVisited((previous) => previous.map((value, i) => value || i === slot));
              }}
              options={(status?.drives ?? ['']).map((file, slot) => ({
                value: slot,
                disabled: status?.available[slot] === false,
                label: (
                  <span className={file || mountedDrives[slot] ? 'text-blue-500' : undefined}>
                    {t('image.drive', { number: slot + 1 })}
                  </span>
                )
              }))}
            />
          </div>
          {visited.map(
            (opened, slot) =>
              opened && (
                <div key={slot} style={{ display: drive === slot ? undefined : 'none' }}>
                  <ImageDrive
                    drive={slot}
                    isOpen={isModalOpen && drive === slot}
                    onMounted={onMounted}
                    status={status}
                    onRefresh={refreshMounted}
                  />
                </div>
              )
          )}
        </div>
      </Modal>
    </>
  );
};
