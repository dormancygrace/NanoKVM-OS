import { useEffect, useState } from 'react';
import { Button } from 'antd';
import { useAtomValue } from 'jotai';
import { HeartIcon, ScaleIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { getInfo } from '@/api/vm';
import { formatVersion } from '@/lib/version';
import { builtinLogo } from '@/jotai/branding';
import { themeAtom } from '@/jotai/settings.ts';
import { GithubIcon } from '@/components/icons/github';
import { Panel } from '@/components/ui/settings.tsx';

import { Community } from './community';
import { Credits } from './credits';

export const About = ({ onOpenLicenses }: { onOpenLicenses: () => void }) => {
  const { t } = useTranslation();
  const theme = useAtomValue(themeAtom);
  const [info, setInfo] = useState<{ application: string; model?: string }>();
  const version = info?.application;
  useEffect(() => {
    let active = true;
    getInfo()
      .then((rsp) => {
        if (active && rsp.code === 0) {
          setInfo(rsp.data);
        }
      })
      .catch(() => {});
    return () => {
      active = false;
    };
  }, []);
  return (
    <div className="space-y-6">
      <div className="flex flex-col items-center space-y-3 text-center">
        <div className="inline-flex p-2">
          <img src={builtinLogo(theme)} alt="NanoKVM OS" className="h-36 w-60 object-contain" />
        </div>
        <div className="text-fg-muted space-y-1 text-sm">
          {info?.model && <p>{info.model}</p>}
          <p>
            {t('settings.about.applicationVersion')}:{' '}
            {version ? `v${formatVersion(version.replace(/^v/, ''))}` : '—'}
          </p>
        </div>
        <p className="text-fg max-w-xl text-sm leading-relaxed">
          {t('settings.about.description')}
        </p>
        <div className="flex flex-wrap items-center justify-center gap-3 pt-2">
          <Credits />
          <Button icon={<ScaleIcon size={16} />} onClick={onOpenLicenses}>
            {t('settings.about.licenses.title')}
          </Button>
          <a
            href="https://github.com/dormancygrace/NanoKVM-OS"
            target="_blank"
            rel="noopener noreferrer"
            className="!text-fg hover:!text-fg-strong inline-flex items-center gap-2 text-sm"
          >
            <GithubIcon size={16} />
            GitHub
          </a>
        </div>
      </div>

      <Panel className="flex gap-4">
        <HeartIcon className="mt-0.5 shrink-0 text-[#f43f5e]" size={22} fill="currentColor" />
        <div className="space-y-1">
          <h3 className="text-fg mt-0 text-sm font-medium">
            {t('settings.about.specialThanksTitle')}
          </h3>
          <p className="text-fg-muted text-sm leading-relaxed">
            {t('settings.about.specialThanksWife')}
          </p>
        </div>
      </Panel>

      <Community />
    </div>
  );
};
