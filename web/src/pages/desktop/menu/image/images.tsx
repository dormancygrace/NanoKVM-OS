import { useCallback, useEffect, useRef, useState } from 'react';
import { Button, Modal, notification, Typography } from 'antd';
import clsx from 'clsx';
import {
  ArrowBigDownDashIcon,
  ArrowBigUpDashIcon,
  LoaderCircleIcon,
  PackageIcon,
  PackageSearchIcon,
  Trash2Icon
} from 'lucide-react';
import { useTranslation } from 'react-i18next';

import * as api from '@/api/storage.ts';
import { showRequestError } from '@/lib/show-request-error.ts';
import { client } from '@/lib/websocket.ts';

const imageUpdatedEvent = 'nanokvm:image-updated';

// Binary units, one decimal from GiB up: ISO sizes are read against GiB.
function imageSize(bytes: number) {
  if (bytes >= 1 << 30) return `${(bytes / (1 << 30)).toFixed(1)} GiB`;
  if (bytes >= 1 << 20) return `${Math.round(bytes / (1 << 20))} MiB`;
  return `${Math.max(1, Math.round(bytes / 1024))} KiB`;
}

type ImagesProps = {
  drive: number;
  isOpen: boolean;
  disabled?: boolean;
  cdrom: boolean;
  setIsMounted: (isMounted: boolean) => void;
};

export const Images = ({ drive, isOpen, cdrom, setIsMounted, disabled }: ImagesProps) => {
  const { t } = useTranslation();
  const [notify, contextHolder] = notification.useNotification();

  const [isLoading, setIsLoading] = useState(false);
  const [images, setImages] = useState<string[]>([]);
  const [sizes, setSizes] = useState<Record<string, number>>({});
  const [mountingImage, setMountingImage] = useState('');
  const [mountedImage, setMountedImage] = useState('');
  const [mountedImages, setMountedImages] = useState<string[]>([]);
  const [isModalOpen, setIsModalOpen] = useState(false);
  const [selectedImage, setSelectedImage] = useState('');
  const [deletingImage, setDeletingImage] = useState('');
  const [forceEjectImage, setForceEjectImage] = useState('');

  // get mounted image
  const getMountedImage = useCallback(() => {
    api
      .getMountedImage(drive)
      .then((rsp) => {
        if (rsp.code !== 0) return;

        const file = rsp.data?.file;
        setMountedImage(file);
        setMountedImages(rsp.data.drives);
        setIsMounted(!!file);
      })
      .catch(() => {
        /* The image list read below reports the failure. */
      });
  }, [drive, setIsMounted]);

  const imageReadInFlight = useRef(false);
  // get image list
  const getImages = useCallback(() => {
    if (imageReadInFlight.current) return;
    imageReadInFlight.current = true;
    setIsLoading(true);

    getMountedImage();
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
      })
      .catch((err) => showRequestError(err))
      .finally(() => {
        imageReadInFlight.current = false;
        setIsLoading(false);
      });
  }, [getMountedImage]);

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
      .mountImage(filename, cdrom, force, drive)
      .then((rsp) => {
        if (rsp.code !== 0) {
          if (rsp.code === -4 && isMounted && !force) {
            setForceEjectImage(image);
          } else {
            openNotification(isMounted);
          }
          return;
        }

        setMountedImage(filename);
        setIsMounted(!!filename);
        getMountedImage();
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

    setSelectedImage(image);
    setIsModalOpen(true);
  }

  // delete image
  function deleteImage() {
    if (!selectedImage || !!deletingImage) return;
    setDeletingImage(selectedImage);

    setIsModalOpen(false);

    api
      .deleteImage(selectedImage)
      .then((rsp) => {
        if (rsp.code !== 0) {
          showRequestError(rsp);
          return;
        }

        getImages();

        setSelectedImage('');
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
      <div className="flex items-center justify-center space-x-2 py-5 text-neutral-400">
        <LoaderCircleIcon className="animate-spin" size={18} />
        <span className="text-sm">{t('image.loading')}</span>
      </div>
    );
  }

  // empty image
  if (images.length === 0) {
    return (
      <div className="flex items-center justify-center space-x-2 py-5 text-neutral-500">
        <PackageSearchIcon size={18} />
        <span className="text-sm">{t('image.empty')}</span>
      </div>
    );
  }

  return (
    <>
      <div className="flex max-h-[400px] flex-col overflow-y-auto pb-2">
        {images.map((image) => (
          <div
            key={image}
            className={clsx(
              'group flex cursor-pointer items-center space-x-1 rounded px-1 py-2 select-none hover:bg-neutral-700/70',
              mountedImage === image && 'text-blue-500',
              (disabled || mountedImages.some((file, i) => i !== drive && file === image)) &&
                'cursor-not-allowed opacity-50'
            )}
            onClick={() => mountImage(image)}
          >
            <div className="flex h-[24px] w-[24px] items-center justify-center">
              {mountingImage === image ? (
                <LoaderCircleIcon className="animate-spin" size={18} />
              ) : (
                <PackageIcon size={18} />
              )}
            </div>

            <div className="flex-1 truncate">{image.replace(/^.*[\\/]/, '')}</div>
            {mountedImages.includes(image) && (
              <span className="shrink-0 text-xs text-blue-500">
                {t('image.drive', { number: mountedImages.indexOf(image) + 1 })}
              </span>
            )}
            {sizes[image] !== undefined && (
              <div className="shrink-0 pl-2 text-xs text-neutral-500 tabular-nums">
                {imageSize(sizes[image])}
              </div>
            )}

            <div className="flex h-[24px] w-[24px] items-center justify-center rounded">
              {mountedImage === image ? (
                <ArrowBigDownDashIcon size={22} className="hidden text-red-500 group-hover:block" />
              ) : (
                <ArrowBigUpDashIcon size={22} className="hidden text-blue-500 group-hover:block" />
              )}
            </div>

            <div
              className={clsx(
                'flex h-[24px] w-[24px] items-center justify-center rounded hover:bg-neutral-500/50',
                mountedImages.includes(image)
                  ? 'cursor-not-allowed text-neutral-500'
                  : 'text-neutral-300 hover:text-red-500'
              )}
              onClick={(e) => showDeleteModal(e, image)}
            >
              {deletingImage === image ? (
                <LoaderCircleIcon className="animate-spin text-red-500" size={16} />
              ) : (
                <Trash2Icon size={16} />
              )}
            </div>
          </div>
        ))}
      </div>

      <Modal
        title={t('image.attention')}
        open={isModalOpen}
        width={520}
        footer={null}
        onCancel={() => setIsModalOpen(false)}
      >
        <div className="flex flex-col items-center pb-10">
          <p>{t('image.deleteConfirm')}</p>
          <Typography.Text code>{selectedImage}</Typography.Text>
        </div>

        <div className="flex justify-center space-x-3 pb-3">
          <Button type="primary" danger onClick={deleteImage}>
            {t('image.okBtn')}
          </Button>
          <Button onClick={() => setIsModalOpen(false)}>{t('image.cancelBtn')}</Button>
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
