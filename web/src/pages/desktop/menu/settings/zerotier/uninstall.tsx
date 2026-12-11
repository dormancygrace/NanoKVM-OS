import { useTranslation } from 'react-i18next';

import * as api from '@/api/extensions/zerotier.ts';

import { ExtensionUninstall } from '../vpn/extension-uninstall.tsx';

type UninstallProps = {
  onSuccess: () => void;
};

export const Uninstall = ({ onSuccess }: UninstallProps) => {
  const { t } = useTranslation();

  return (
    <ExtensionUninstall
      label={t('settings.zerotier.uninstall')}
      description={t('settings.zerotier.uninstallDesc')}
      purgeLabel={t('settings.zerotier.uninstallPurge')}
      warning={t('settings.zerotier.uninstallWarning')}
      okText={t('settings.zerotier.okBtn')}
      cancelText={t('settings.zerotier.cancelBtn')}
      failedText={t('settings.zerotier.error.uninstallFailed')}
      uninstall={api.uninstall}
      onSuccess={onSuccess}
    />
  );
};
