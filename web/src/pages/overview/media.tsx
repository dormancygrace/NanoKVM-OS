import { useTranslation } from 'react-i18next';

import { useVirtualDisk } from '@/hooks/useVirtualDisk.ts';
import { DownloadImage } from '@/pages/desktop/menu/download.tsx';
import { Image } from '@/pages/desktop/menu/image';
import { Tips } from '@/pages/desktop/menu/image/tips.tsx';

const card = 'border-line bg-surface rounded-xl border p-4 md:p-5';
const heading = 'text-fg-strong m-0 text-base font-semibold';

// The drives the computer is given and the images they hold, as one page:
// what the remote screen has as two menus of its bar. onSetup opens the USB
// settings, where the virtual disk is switched on.
export const Media = ({ onSetup }: { onSetup: () => void }) => {
  const { t } = useTranslation();
  const disk = useVirtualDisk();

  return (
    <div className="flex w-full max-w-[600px] flex-col gap-4">
      <section className={card}>
        <div className="mb-4 flex items-center gap-1">
          <h2 className={heading}>{t('media.drives')}</h2>
          {disk === true && <Tips />}
        </div>
        <Image inline onSetup={onSetup} />
      </section>
      {disk === true && (
        <section className={card}>
          <h2 className={heading}>{t('download.title')}</h2>
          <p className="text-fg-muted mt-1 mb-4 text-sm">{t('media.addHint')}</p>
          <DownloadImage inline />
        </section>
      )}
    </div>
  );
};
