import { useCallback, useEffect, useRef, useState } from 'react';
import { Alert, Button, Divider, Modal, Segmented } from 'antd';
import clsx from 'clsx';
import { useSetAtom } from 'jotai';
import { DiscIcon, PlusIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import * as api from '@/api/storage.ts';
import {
  getVirtualDevice,
  setImageDrives,
  usbCompositionChangedEvent
} from '@/api/virtual-device.ts';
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
  // As a page of its own: the drives without the button and the dialog.
  // onSetup: opens the USB settings, where the virtual disk is switched on.
  inline?: boolean;
  onSetup?: () => void;
};

export const Image = ({
  tooltipPlacement = 'bottom',
  label = false,
  className,
  inline = false,
  onSetup
}: ImageProps) => {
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
  const [mountedDrives, setMountedDrives] = useState([false, false, false, false]);
  // The configured count, for administrators of a server that has one.
  const [imageDrives, setImageDriveCount] = useState<number | null>(null);
  const [driveChange, setDriveChange] = useState<{
    from: number;
    count: number;
    expected: number;
  } | null>(null);
  const [changingDrives, setChangingDrives] = useState(false);
  // The disk stays on while the count changes: the menu stays open until the
  // live status, which the change makes unknown for a moment, is read again.
  const changingRef = useRef(false);
  const loadDriveCount = useCallback(() => {
    getVirtualDevice()
      .then((rsp) => {
        const count = rsp.code === 0 && rsp.data?.disk ? rsp.data.imageDrives : undefined;
        setImageDriveCount(typeof count === 'number' ? count : null);
      })
      .catch(() => setImageDriveCount(null));
  }, []);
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
    if (inline) loadDriveCount();
  }, [inline, loadDriveCount]);
  useEffect(() => {
    window.addEventListener('nanokvm:image-updated', refreshMounted);
    // Capability refreshes keep all session owners mounted. Disable the trigger
    // until live USB status confirms the result, including a failed Apply.
    window.addEventListener(usbCompositionChangedEvent, refreshMounted);
    window.addEventListener(usbCompositionChangedEvent, loadDriveCount);
    return () => {
      window.removeEventListener('nanokvm:image-updated', refreshMounted);
      window.removeEventListener(usbCompositionChangedEvent, refreshMounted);
      window.removeEventListener(usbCompositionChangedEvent, loadDriveCount);
    };
  }, [refreshMounted, loadDriveCount]);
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
    if (diskEnabled !== null) changingRef.current = false;
    if (disabled && !changingRef.current) toggleModal(false);
  }, [diskEnabled, disabled, toggleModal]);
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
    loadDriveCount();
    toggleModal(true);
  }

  // The drives the computer sees: a drive above the configured count stays
  // while it holds a medium, and an upgraded device keeps its four drives
  // until USB restarts. Drive 1 always has one.
  const presentDrives = (status?.drives ?? ['']).flatMap((_, slot) =>
    slot === 0 || status?.available[slot] ? [slot] : []
  );
  const present = presentDrives[presentDrives.length - 1] + 1;
  // Tabs are for the configured drives, and for one above them that holds a
  // medium. Without the count (not an administrator, an older server): all
  // the computer sees.
  const shownDrives = presentDrives.filter(
    (slot) =>
      imageDrives === null || slot < imageDrives || !!status?.drives[slot] || mountedDrives[slot]
  );
  // Empty drives the computer still sees above the count: they go when USB
  // restarts with the count, which is offered instead of add and remove.
  const hasExtra = imageDrives !== null && !!status?.presented && present > imageDrives;
  // The server drops the whole tail or none of it. A mounted image there
  // must be ejected first, and an unreadable drive is not known to be empty.
  const canDropExtra =
    hasExtra &&
    !changingDrives &&
    !shownDrives.some((slot) => slot >= imageDrives) &&
    !status.errors.slice(imageDrives).some(Boolean);
  // Add and remove act on the last drive the computer sees.
  const driveTotal = imageDrives !== null && status?.presented && !hasExtra ? present : null;
  // The selected drive is one with a tab.
  const shownKey = shownDrives.join();
  useEffect(() => {
    const shown = shownKey.split(',').map(Number);
    setDrive((current) => (shown.includes(current) ? current : shown[0]));
  }, [shownKey]);
  const canAddDrive = driveTotal !== null && driveTotal < 4 && !changingDrives;
  const canRemoveDrive =
    driveTotal !== null &&
    driveTotal > 1 &&
    drive === driveTotal - 1 &&
    !status?.drives[drive] &&
    !mountedDrives[drive] &&
    !changingDrives;

  function confirmDriveCount(count: number) {
    if (driveTotal !== null && imageDrives !== null)
      setDriveChange({ from: driveTotal, count, expected: imageDrives });
  }

  async function changeDrives() {
    if (!driveChange) return;
    const { from, count, expected } = driveChange;
    setChangingDrives(true);
    changingRef.current = true;
    try {
      const rsp = await setImageDrives(count, expected, from);
      if (rsp.code !== 0) {
        changingRef.current = false;
        if (rsp.code === -5 || rsp.code === -6) {
          loadDriveCount();
          refreshMounted();
        }
        showRequestError(rsp);
        return;
      }
      setImageDriveCount(rsp.data?.imageDrives ?? count);
      setDrive((selected) => (count > from ? count - 1 : Math.min(selected, count - 1)));
    } catch (error) {
      changingRef.current = false;
      showRequestError(error);
    } finally {
      setChangingDrives(false);
      setDriveChange(null);
    }
  }
  const off = diskEnabled === false || (diskEnabled === null && !knownEnabled);
  if (off && !inline) return null;

  const drives = (
    <div className="flex flex-col gap-6">
      {status?.errors.some(Boolean) && (
        <Alert type="error" showIcon title={status.errors.filter(Boolean).join('; ')} />
      )}
      <div className="flex items-center gap-2 overflow-x-auto">
        {/* One drive is named; a switch is for choosing between several. */}
        {shownDrives.length === 1 && (
          <span
            className={clsx(
              'text-sm font-medium',
              status?.drives[shownDrives[0]] || mountedDrives[shownDrives[0]]
                ? 'text-accent'
                : 'text-fg'
            )}
          >
            {t('image.drive', { number: shownDrives[0] + 1 })}
          </span>
        )}
        {shownDrives.length > 1 && (
          <Segmented
            value={drive}
            onChange={(slot) => {
              setDrive(slot);
              setVisited((previous) => previous.map((value, i) => value || i === slot));
            }}
            options={shownDrives.map((slot) => ({
              value: slot,
              label: (
                <span
                  className={
                    status?.drives[slot] || mountedDrives[slot] ? 'text-accent' : undefined
                  }
                >
                  {t('image.drive', { number: slot + 1 })}
                </span>
              )
            }))}
          />
        )}
        {canDropExtra && (
          <Button
            size="small"
            className="ml-auto"
            title={t('image.leftoverDrives', { count: present })}
            onClick={() =>
              setDriveChange({ from: present, count: imageDrives, expected: imageDrives })
            }
          >
            {t('image.dropLeftoverDrives', { count: present - imageDrives })}
          </Button>
        )}
        {canAddDrive && (
          <Button
            type="text"
            aria-label={t('image.addDrive')}
            title={t('image.addDrive')}
            icon={<PlusIcon size={16} />}
            onClick={() => confirmDriveCount(driveTotal + 1)}
          />
        )}
        {canRemoveDrive && (
          <Button
            type="text"
            danger
            className="ml-auto"
            onClick={() => confirmDriveCount(driveTotal - 1)}
          >
            {t('image.removeDrive', { number: drive + 1 })}
          </Button>
        )}
      </div>
      {visited.map(
        (opened, slot) =>
          opened && (
            <div key={slot} style={{ display: drive === slot ? undefined : 'none' }}>
              <ImageDrive
                drive={slot}
                isOpen={(inline || isModalOpen) && drive === slot}
                onMounted={onMounted}
                status={status}
                onRefresh={refreshMounted}
              />
            </div>
          )
      )}
    </div>
  );
  const driveCount = (
    <Modal
      title={
        driveChange !== null && driveChange.count === driveChange.expected
          ? t('image.dropLeftoverTitle')
          : driveChange !== null && driveChange.count < driveChange.from
            ? t('image.removeDriveTitle', { number: driveChange.from })
            : t('image.addDriveTitle')
      }
      open={driveChange !== null}
      okText={t('image.okBtn')}
      cancelText={t('image.cancelBtn')}
      confirmLoading={changingDrives}
      onOk={() => void changeDrives()}
      onCancel={() => setDriveChange(null)}
    >
      {driveChange !== null && driveChange.count === driveChange.expected && (
        <p>{t('image.leftoverDrives', { count: driveChange.from })}</p>
      )}
      <p>{t('image.driveReconnect')}</p>
      {driveChange !== null && driveChange.count > driveChange.from && (
        <p>{t('image.addDriveHint')}</p>
      )}
    </Modal>
  );

  if (inline) {
    // not known yet: nothing, instead of a notice that goes a moment later
    if (diskEnabled === null && !knownEnabled) return null;
    if (off) {
      return (
        <Alert
          type="info"
          showIcon
          title={t('media.off')}
          description={t('media.offHint')}
          action={
            onSetup && (
              <Button size="small" onClick={onSetup}>
                {t('media.setup')}
              </Button>
            )
          }
        />
      );
    }
    return (
      <>
        {drives}
        {driveCount}
      </>
    );
  }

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
              : 'rounded-control flex h-[30px] w-[30px] items-center justify-center',
            disabled
              ? 'text-fg-muted cursor-not-allowed opacity-45'
              : label
                ? ['hover:bg-tint/10 cursor-pointer', isMounted && 'text-accent']
                : [
                    'hover:bg-tint/10 cursor-pointer',
                    isMounted ? 'text-accent' : 'hover:text-fg-strong text-fg'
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

        {drives}
      </Modal>

      {driveCount}
    </>
  );
};
