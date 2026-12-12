import { useTranslation } from 'react-i18next';

import { useVirtualDisk } from '@/hooks/useVirtualDisk.ts';
import { PanelTitle } from '@/components/ui/settings.tsx';
import { DownloadImage } from '@/pages/desktop/menu/download.tsx';
import { Image } from '@/pages/desktop/menu/image';
import { Tips } from '@/pages/desktop/menu/image/tips.tsx';

// As a page of the settings is: in the middle, its parts under a line each.
const part = 'border-line border-t pt-4';

// The drives the computer is given and the images they hold, as one page:
// what the remote screen has as two menus of its bar. onSetup opens the USB
// settings, where the virtual disk is switched on.
export const Media = ({ onSetup }: { onSetup: () => void }) => {
  const { t } = useTranslation();
  const disk = useVirtualDisk();

  return (
    <div className="mx-auto flex w-full max-w-[600px] flex-col gap-6">
      <section className={part}>
        <div className="mb-4 flex items-center gap-1">
          <PanelTitle>{t('media.drives')}</PanelTitle>
          {disk === true && <Tips />}
        </div>
        <Image inline onSetup={onSetup} />
      </section>
      {disk === true && (
        <section className={part}>
          <PanelTitle>{t('download.title')}</PanelTitle>
          <p className="text-fg-muted mt-1 mb-4 text-xs">{t('media.addHint')}</p>
          <DownloadImage inline />
        </section>
      )}
    </div>
  );
};
