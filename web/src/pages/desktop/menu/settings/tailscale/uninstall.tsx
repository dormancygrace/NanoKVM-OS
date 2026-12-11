import { useTranslation } from 'react-i18next';

import * as api from '@/api/extensions/tailscale.ts';

import { ExtensionUninstall } from '../vpn/extension-uninstall.tsx';

type UninstallProps = {
  onSuccess: () => void;
};

export const Uninstall = ({ onSuccess }: UninstallProps) => {
  const { t } = useTranslation();

  return (
    <ExtensionUninstall
      label={t('settings.tailscale.uninstall')}
      description={t('settings.tailscale.uninstallDesc')}
      purgeLabel={t('settings.tailscale.uninstallPurge')}
      okText={t('settings.tailscale.okBtn')}
      cancelText={t('settings.tailscale.cancelBtn')}
      failedText={t('error.requestFailed')}
      uninstall={api.uninstall}
      onSuccess={onSuccess}
    />
  );
};
