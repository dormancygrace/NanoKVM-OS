import { useTranslation } from 'react-i18next';

import * as api from '@/api/extensions/netbird.ts';

import { ExtensionUninstall } from '../vpn/extension-uninstall.tsx';

type UninstallProps = {
  onSuccess: () => void;
};

export const Uninstall = ({ onSuccess }: UninstallProps) => {
  const { t } = useTranslation();

  return (
    <ExtensionUninstall
      label={t('settings.netbird.uninstall')}
      description={t('settings.netbird.uninstallDesc')}
      purgeLabel={t('settings.netbird.uninstallPurge')}
      warning={t('settings.netbird.uninstallWarning')}
      okText={t('settings.netbird.okBtn')}
      cancelText={t('settings.netbird.cancelBtn')}
      failedText={t('settings.netbird.error.uninstallFailed')}
      uninstall={api.uninstall}
      onSuccess={onSuccess}
    />
  );
};
