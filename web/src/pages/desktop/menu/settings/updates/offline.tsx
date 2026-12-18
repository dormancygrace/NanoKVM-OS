import { useRef, useState } from 'react';
import { Alert, Button, Modal, Progress } from 'antd';
import { useTranslation } from 'react-i18next';

import { installOfflineUpdate } from '@/api/updates.ts';
import { requestErrorText } from '@/lib/request-error.ts';

const maxBundleSize = 256 * 1024 * 1024;

export const OfflineUpdate = ({
  disabled,
  onBusy,
  onChange
}: {
  disabled: boolean;
  onBusy: (busy: boolean) => void;
  onChange: () => Promise<void>;
}) => {
  const { t } = useTranslation();
  const input = useRef<HTMLInputElement>(null);
  const [file, setFile] = useState<File>();
  const [percent, setPercent] = useState<number | null>(null);
  const [error, setError] = useState<string | null>(null);
  const uploading = percent !== null;
  const validSize = !!file && file.size > 0 && file.size <= maxBundleSize;

  async function install() {
    if (!file || !validSize || disabled || uploading) return;
    onBusy(true);
    setPercent(0);
    setError(null);
    try {
      const rsp = await installOfflineUpdate(file, setPercent);
      if (rsp.code !== 0) throw rsp;
      setFile(undefined);
    } catch (err) {
      setError(requestErrorText(err, t('settings.updates.requestFailed')));
    } finally {
      await onChange();
      setPercent(null);
      onBusy(false);
    }
  }

  return (
    <>
      <input
        ref={input}
        type="file"
        accept=".tar"
        className="hidden"
        onChange={(event) => {
          setFile(event.target.files?.[0]);
          setError(null);
          event.target.value = '';
        }}
      />
      <Button disabled={disabled} onClick={() => input.current?.click()}>
        {t('settings.updates.offline.install')}
      </Button>
      <Modal
        open={!!file}
        title={t('settings.updates.offline.install')}
        okText={t('settings.updates.apk.install')}
        cancelText={t('download.cancel')}
        okButtonProps={{ disabled: disabled || !validSize }}
        confirmLoading={uploading}
        cancelButtonProps={{ disabled: uploading }}
        closable={!uploading}
        maskClosable={!uploading}
        keyboard={!uploading}
        onOk={install}
        onCancel={() => setFile(undefined)}
      >
        <p className="break-all">{file?.name}</p>
        <p>{t('settings.updates.apk.confirm')}</p>
        {percent !== null && (
          <div role="status">
            {percent === 100 ? t('download.finishing') : t('download.uploading')}
            <Progress percent={percent} status="active" />
          </div>
        )}
        {file && !validSize && (
          <Alert showIcon type="error" title={t('settings.updates.offline.invalidSize')} />
        )}
        {error && <Alert showIcon type="error" title={error} />}
      </Modal>
    </>
  );
};
