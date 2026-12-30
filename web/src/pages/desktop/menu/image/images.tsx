import { useCallback, useEffect, useRef, useState } from 'react';
import { Button, Modal, notification, Typography } from 'antd';
import clsx from 'clsx';
import {
  ArrowBigDownDashIcon,
  ArrowBigUpDashIcon,
  PackageIcon,
  PackageSearchIcon,
  Trash2Icon
} from 'lucide-react';
import { useTranslation } from 'react-i18next';

import * as api from '@/api/storage.ts';
import { showRequestError } from '@/lib/show-request-error.ts';
import { client } from '@/lib/websocket.ts';
import { Spinner } from '@/components/ui/spinner.tsx';

const imageUpdatedEvent = 'nanokvm:image-updated';

// Binary units, one decimal from GiB up: ISO sizes are read against GiB.
function imageSize(bytes: number) {
  if (bytes >= 1 << 30) return `${(bytes / (1 << 30)).toFixed(1)} GiB`;
  if (bytes >= 1 << 20) return `${Math.round(bytes / (1 << 20))} MiB`;
  return `${Math.max(1, Math.round(bytes / 1024))} KiB`;
}

// Images on the memory card of a NanoKVM Pro, and the card itself as the
// computer's disk (server-cpp/src/storage/card.hpp).
const onCard = (image: string) => image.startsWith('/media/card/');
const isCard = (image: string) => image.startsWith('/dev/mmcblk');

type ImagesProps = {
  drive: number;
  isOpen: boolean;
  disabled?: boolean;
  cdrom: boolean;
  mountedImages: string[];
  onRefresh: () => Promise<void>;
};

export const Images = ({
  drive,
  isOpen,
  cdrom,
  mountedImages,
  onRefresh,
  disabled
}: ImagesProps) => {
  const { t } = useTranslation();
  const [notify, contextHolder] = notification.useNotification();

  const [isLoading, setIsLoading] = useState(false);
  const [images, setImages] = useState<string[]>([]);
  const [card, setCard] = useState<string>();
  const [sizes, setSizes] = useState<Record<string, number>>({});
  const [mountingImage, setMountingImage] = useState('');
  const mountedImage = mountedImages[drive] ?? '';
  const [selectedImage, setSelectedImage] = useState<{ path: string; card?: string }>();
  const [deletingImage, setDeletingImage] = useState('');
  const [forceEjectImage, setForceEjectImage] = useState('');

  const imageReadInFlight = useRef(false);
  // get image list
  const getImages = useCallback(() => {
    if (imageReadInFlight.current) return;
    imageReadInFlight.current = true;
    setIsLoading(true);

    api
      .getImages()
      .then((rsp) => {
        if (rsp.code !== 0) {
          return;
        }

        const files = rsp.data?.files;

        if (files?.length > 0) {
          setImages(files);
        } else {
          setImages([]);
        }
        setSizes(rsp.data?.sizes ?? {});
        setCard(rsp.data?.card);
      })
      .catch((err) => showRequestError(err))
      .finally(() => {
        imageReadInFlight.current = false;
        setIsLoading(false);
      });
  }, []);

  useEffect(() => {
    if (!isOpen) return;

    getImages();

    const handleImageUpdated = () => {
      getImages();
    };
    window.addEventListener(imageUpdatedEvent, handleImageUpdated);

    return () => {
      window.removeEventListener(imageUpdatedEvent, handleImageUpdated);
    };
  }, [isOpen, getImages]);

  // mount/unmount image
  function mountImage(image: string, force = false) {
    if (mountingImage || disabled || mountedImages.some((file, i) => i !== drive && file === image))
      return;
    setMountingImage(image);

    client.close();

    const isMounted = mountedImage === image;
    const filename = isMounted ? '' : image;

    api
      .mountImage(filename, cdrom, force, drive, card)
      .then(async (rsp) => {
        if (rsp.code !== 0) {
          if (rsp.code === -4 && isMounted && !force) {
            setForceEjectImage(image);
          } else {
            openNotification(isMounted);
            // Another card may be in the slot.
            if (onCard(image)) getImages();
          }
          return;
        }

        await onRefresh();
      })
      .catch(() => openNotification(isMounted))
      .finally(() => {
        setMountingImage('');
        client.connect();
      });
  }

  // show delete image modal
  function showDeleteModal(e: any, image: string) {
    e.stopPropagation();

    const isMounted = mountedImage === image;
    const isDeleting = deletingImage !== '';

    if (isMounted || mountedImages.includes(image) || isDeleting) {
      return;
    }

    // The list can refresh while the confirmation is open. Keep the card that owned the image.
    setSelectedImage({ path: image, card });
  }

  // delete image
  function deleteImage() {
    if (!selectedImage || !!deletingImage) return;
    setDeletingImage(selectedImage.path);
    setSelectedImage(undefined);

    api
      .deleteImage(selectedImage.path, selectedImage.card)
      .then((rsp) => {
        if (rsp.code !== 0) {
          showRequestError(rsp);
          return;
        }

        getImages();
      })
      .catch((err) => showRequestError(err))
      .finally(() => {
        setDeletingImage('');
      });
  }

  // show mount/unmount failed notification
  function openNotification(isMounted: boolean) {
    const message = isMounted ? 'image.unmountFailed' : 'image.mountFailed';
    const description = isMounted ? 'image.unmountDesc' : 'image.mountDesc';

    notify.open({
      message: t(message),
      description: t(description),
      duration: 10
    });
  }

  // loading
  if (isLoading) {
    return (
      <div className="text-fg-muted flex items-center justify-center space-x-2 py-5">
        <Spinner size={18} />
        <span className="text-sm">{t('image.loading')}</span>
      </div>
    );
  }

  const shown = isCard(mountedImage) ? [mountedImage, ...images] : images;

  // empty image
  if (shown.length === 0) {
    return (
      <div className="text-fg-muted flex items-center justify-center space-x-2 py-5">
        <PackageSearchIcon size={18} />
        <span className="text-sm">{t('image.empty')}</span>
      </div>
    );
  }

  return (
    <>
      <div className="flex max-h-[400px] flex-col overflow-y-auto pb-2">
        {shown.map((image) => (
          <div
            key={image}
            className={clsx(
              'group hover:bg-tint/10 rounded-control flex cursor-pointer items-center space-x-1 px-1 py-2 select-none',
              mountedImage === image && 'text-accent',
              (disabled || mountedImages.some((file, i) => i !== drive && file === image)) &&
                'cursor-not-allowed opacity-50'
            )}
            onClick={() => mountImage(image)}
          >
            <div className="flex h-[24px] w-[24px] items-center justify-center">
              {mountingImage === image ? <Spinner size={18} /> : <PackageIcon size={18} />}
            </div>

            <div className="flex-1 truncate">
              {isCard(image) ? t('settings.files.card.title') : image.replace(/^.*[\\/]/, '')}
            </div>
            {onCard(image) && (
              <span className="text-fg-muted shrink-0 text-xs">
                {t('settings.files.card.title')}
              </span>
            )}
            {mountedImages.includes(image) && (
              <span className="text-accent shrink-0 text-xs">
                {t('image.drive', { number: mountedImages.indexOf(image) + 1 })}
              </span>
            )}
            {sizes[image] !== undefined && (
              <div className="text-fg-muted shrink-0 pl-2 text-xs tabular-nums">
                {imageSize(sizes[image])}
              </div>
            )}

            <div className="rounded-control flex h-[24px] w-[24px] items-center justify-center">
              {mountedImage === image ? (
                <ArrowBigDownDashIcon size={22} className="text-danger hidden group-hover:block" />
              ) : (
                <ArrowBigUpDashIcon size={22} className="text-accent hidden group-hover:block" />
              )}
            </div>

            <div
              className={clsx(
                'hover:bg-tint/15 rounded-control flex h-[24px] w-[24px] items-center justify-center',
                mountedImages.includes(image)
                  ? 'text-fg-muted cursor-not-allowed'
                  : 'text-fg hover:text-danger'
              )}
              onClick={(e) => showDeleteModal(e, image)}
            >
              {deletingImage === image ? (
                <Spinner className="text-danger" />
              ) : (
                <Trash2Icon size={16} />
              )}
            </div>
          </div>
        ))}
      </div>

      <Modal
        title={t('image.attention')}
        open={!!selectedImage}
        footer={null}
        onCancel={() => setSelectedImage(undefined)}
      >
        <div className="flex flex-col items-center pb-10">
          <p>{t('image.deleteConfirm')}</p>
          <Typography.Text code>{selectedImage?.path}</Typography.Text>
        </div>

        <div className="flex justify-center space-x-3 pb-3">
          <Button type="primary" danger onClick={deleteImage}>
            {t('image.okBtn')}
          </Button>
          <Button onClick={() => setSelectedImage(undefined)}>{t('image.cancelBtn')}</Button>
        </div>
      </Modal>

      <Modal
        title={t('image.forceEject')}
        open={!!forceEjectImage}
        okText={t('image.forceEject')}
        cancelText={t('image.cancelBtn')}
        okButtonProps={{ danger: true }}
        onOk={() => {
          const image = forceEjectImage;
          setForceEjectImage('');
          mountImage(image, true);
        }}
        onCancel={() => setForceEjectImage('')}
      >
        <p>{t('image.forceEjectDesc')}</p>
      </Modal>

      {contextHolder}
    </>
  );
};
