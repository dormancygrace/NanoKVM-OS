import { Button } from 'antd';
import { DownloadIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { Spinner } from '@/components/ui/spinner.tsx';

// The nanokvm-zeroclaw add-on from the NanoKVM repository: one APK transaction, no progress to show.
type SidebarInstallProps = {
  disabled?: boolean;
  isInstalling: boolean;
  onInstall: () => void | Promise<void>;
};

export const SidebarInstall = ({ disabled, isInstalling, onInstall }: SidebarInstallProps) => {
  const { t } = useTranslation();

  return (
    <div className="flex flex-1 flex-col items-center overflow-y-auto px-6 pt-10 pb-10">
      {/* Icon */}
      <div className="border-tint/[0.08] bg-tint/[0.04] mb-5 flex h-12 w-12 items-center justify-center rounded-2xl border">
        <DownloadIcon className="text-info" size={22} />
      </div>

      <div className="w-full max-w-xs text-center">
        <div className="text-fg text-sm font-semibold">{t('picoclaw.install.requiredTitle')}</div>
        <div className="text-fg-muted mt-2 text-xs leading-5">
          {isInstalling
            ? t('picoclaw.install.progressDescription')
            : t('picoclaw.install.requiredDescription')}
        </div>

        {isInstalling && (
          <div className="text-fg-muted mt-6 flex items-center justify-center gap-2 text-xs">
            <Spinner className="text-info" size={14} />
            {t('picoclaw.install.installing')}
          </div>
        )}

        <div className="mt-6 flex justify-center">
          {!isInstalling && (
            <Button
              icon={<DownloadIcon size={13} />}
              disabled={disabled}
              onClick={() => void onInstall()}
              type="primary"
            >
              {t('picoclaw.install.install')}
            </Button>
          )}
        </div>
      </div>
    </div>
  );
};
